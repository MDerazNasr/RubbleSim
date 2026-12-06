// P7.13: a path's clearance over time, and where it stops changing.
#include "rubblesim/sim/InputSource.h"
#include "rubblesim/sim/PathTimeline.h"
#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"

#include <doctest/doctest.h>

#include <stdexcept>
#include <vector>

using rubblesim::PathClearance;
using rubblesim::PathTimeline;

namespace {

// A clearance with `blocked` of 100 cells blocked now, of 40 at the start.
PathClearance clearance(std::size_t blocked) {
  PathClearance path;
  path.cells = 100;
  path.blockedAtStart = 40;
  path.blockedNow = blocked;
  path.cleared = 40 - std::min<std::size_t>(blocked, 40);
  return path;
}

} // namespace

TEST_CASE("Samples are taken once per interval, at tick times") {
  CHECK_THROWS_AS(PathTimeline(0.0), std::invalid_argument);
  PathTimeline timeline(0.25);
  // 120 ticks a second, the time kept as a running sum: after 30 ticks it
  // is 0.24999999999999997, a hair short of 0.25.
  int taken = 0;
  double t = 0.0;
  for (int tick = 0; tick <= 240; ++tick) {
    taken += timeline.record(t, clearance(40)) ? 1 : 0;
    t += 1.0 / 120.0;
  }
  CHECK(taken == 9); // 0, 0.25, ... 2.0
  REQUIRE(timeline.all().size() == 9);
  CHECK(timeline.all()[1].seconds == doctest::Approx(0.25));
  CHECK(timeline.all()[1].seconds < 0.25); // taken at tick 30, not 31
  CHECK(timeline.all()[8].seconds == doctest::Approx(2.0));
  CHECK_FALSE(timeline.due(2.1));
  CHECK(timeline.due(2.25));
  timeline.clear();
  CHECK(timeline.due(7.3)); // empty: the next call is a first sample
}

TEST_CASE("The report: one line a second, then the flattest stretch") {
  PathTimeline timeline(0.5);
  // Cleared steadily for 2 s, then stuck for 2.5 s.
  const std::vector<std::size_t> blocked{40, 35, 30, 25, 20,
                                         20, 20, 20, 20, 20};
  for (std::size_t i = 0; i < blocked.size(); ++i) {
    timeline.record(0.5 * static_cast<double>(i), clearance(blocked[i]));
  }
  const auto lines = timeline.describe(1.0);
  REQUIRE(lines.size() == 5);
  CHECK(lines[0] == "over time   0.0 s:  60.0% free,   0.0% cleared");
  CHECK(lines[2] == "over time   2.0 s:  80.0% free,  50.0% cleared");
  const PathTimeline::Stretch flat = timeline.longestFlat();
  CHECK(flat.fromSeconds == doctest::Approx(2.0));
  CHECK(flat.toSeconds == doctest::Approx(4.5));
  CHECK(flat.length() == doctest::Approx(2.5));
}

TEST_CASE("Flat stretches: small wobbles stay flat, steady creep doesn't") {
  PathTimeline timeline(1.0);
  // 70, 70.3, 70.1, 70.4: within half a point of 70 for 3 s. Then a slow
  // creep of 0.3 points a second, which adds up past the tolerance.
  const std::vector<float> free{70.0F, 70.3F, 70.1F, 70.4F,
                                70.7F, 71.0F, 71.3F, 71.6F};
  for (std::size_t i = 0; i < free.size(); ++i) {
    PathClearance path;
    path.cells = 1000;
    path.blockedNow =
        static_cast<std::size_t>(1000.0F - free[i] * 10.0F + 0.5F);
    timeline.record(static_cast<double>(i), path);
  }
  const PathTimeline::Stretch flat = timeline.longestFlat(0.5F);
  CHECK(flat.fromSeconds == doctest::Approx(0.0));
  CHECK(flat.toSeconds == doctest::Approx(3.0));
  PathTimeline single;
  single.record(0.0, clearance(10));
  CHECK(single.longestFlat().length() == 0.0);
}

TEST_CASE("The narrow path: clutter shifts along, then jams") {
  const rubblesim::Scenario scenario =
      rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/narrow_path.json");
  REQUIRE(scenario.path);
  rubblesim::Scene scene = rubblesim::buildScene(scenario);
  CHECK(scene.warnings.empty()); // all the clutter fits
  const glm::vec2 half{scenario.arena.width / 2.0F,
                       scenario.arena.depth / 2.0F};
  rubblesim::OccupancyGrid grid(-half, half, 0.1F);
  const auto pusher = scene.world.frame().pusherId;
  rubblesim::ScriptedInput drive(
      rubblesim::driveKeys(scenario.drive, scenario.stepsPerSecond));
  PathTimeline timeline;
  const auto sample = [&] {
    const double t = scene.world.frame().timeSeconds;
    if (timeline.due(t)) {
      grid.update(scene.world.objects(), pusher);
      timeline.record(t,
                      grid.clearance(scenario.path->min, scenario.path->max));
    }
  };
  sample();
  for (int i = 0; i < 1200; ++i) {
    scene.world.step(drive.commandFor(scene.world.tick()));
    sample();
  }
  const auto samples = timeline.all();
  REQUIRE(samples.size() == 41); // 10 s at 0.25 s
  // Shifted: lots cleared from where it stood, but less of the corridor
  // freed, because the clutter is pushed along it, not out of it.
  const auto &end = samples.back();
  CHECK(end.clearedPercent > 70.0F);
  CHECK(end.freePercent > samples.front().freePercent);
  CHECK(end.freePercent - samples.front().freePercent <
        end.clearedPercent / 2.0F);
  // Jammed: a long flat stretch that starts while the drive still pushes
  // (it pushes for 8 s).
  const PathTimeline::Stretch flat = timeline.longestFlat();
  CAPTURE(flat.fromSeconds);
  CHECK(flat.fromSeconds < 7.0);
  CHECK(flat.length() > 3.0);
}
