#include "rubblesim/profiling/FrameProfile.h"
#include "rubblesim/profiling/ScopedTimer.h"
#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

#include <chrono>
#include <stdexcept>
#include <thread>
#include <vector>

using rubblesim::FrameProfile;
using rubblesim::FrameSections;
using rubblesim::FrameTimeHistory;
using rubblesim::ScopedTimer;

TEST_CASE("A scoped timer adds its block's time to the total") {
  double total = 0.0;
  {
    const ScopedTimer timer(total);
    CHECK(total == 0.0); // nothing added until the block ends
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  CHECK(total >= 0.005);
  CHECK(total < 1.0); // seconds, not milliseconds or nanoseconds

  // A second block adds to the total rather than replacing it.
  const double first = total;
  {
    const ScopedTimer timer(total);
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  CHECK(total >= first + 0.005);
}

TEST_CASE("An empty history reads as zero") {
  const FrameTimeHistory history;
  CHECK(history.capacity() == FrameTimeHistory::kDefaultCapacity);
  CHECK(history.size() == 0);
  CHECK(history.latest() == 0.0);
  CHECK(history.average() == 0.0);
  CHECK(history.worst() == 0.0);
  std::vector<float> values{1.0F};
  history.copyMilliseconds(values);
  CHECK(values.empty());
}

TEST_CASE("A history gives the latest, average and worst value") {
  FrameTimeHistory history(4);
  history.push(0.010);
  history.push(0.030);
  history.push(0.020);
  CHECK(history.size() == 3);
  CHECK(history.latest() == doctest::Approx(0.020));
  CHECK(history.average() == doctest::Approx(0.020));
  CHECK(history.worst() == doctest::Approx(0.030));

  std::vector<float> values;
  history.copyMilliseconds(values);
  REQUIRE(values.size() == 3);
  CHECK(values[0] == doctest::Approx(10.0F)); // oldest first, in ms
  CHECK(values[1] == doctest::Approx(30.0F));
  CHECK(values[2] == doctest::Approx(20.0F));
}

TEST_CASE("A full history replaces its oldest values") {
  FrameTimeHistory history(3);
  for (int i = 1; i <= 5; ++i) {
    history.push(0.001 * i); // 1 to 5 ms; 1 and 2 are pushed out
  }
  CHECK(history.size() == 3);
  CHECK(history.latest() == doctest::Approx(0.005));
  CHECK(history.average() == doctest::Approx(0.004));
  CHECK(history.worst() == doctest::Approx(0.005));

  std::vector<float> values;
  history.copyMilliseconds(values);
  REQUIRE(values.size() == 3);
  CHECK(values[0] == doctest::Approx(3.0F));
  CHECK(values[1] == doctest::Approx(4.0F));
  CHECK(values[2] == doctest::Approx(5.0F));

  // An old spike drops out of the worst once it is pushed out.
  FrameTimeHistory spike(2);
  spike.push(0.100);
  spike.push(0.001);
  spike.push(0.002);
  CHECK(spike.worst() == doctest::Approx(0.002));
}

TEST_CASE("A cleared history starts again; a history needs room") {
  FrameTimeHistory history(2);
  history.push(0.5);
  history.push(0.7);
  history.clear();
  CHECK(history.size() == 0);
  CHECK(history.worst() == 0.0);
  history.push(0.1);
  CHECK(history.average() == doctest::Approx(0.1)); // old values are gone

  CHECK_THROWS_AS(FrameTimeHistory(0), std::invalid_argument);
}

TEST_CASE("A frame profile records each section") {
  FrameProfile profile;
  FrameSections sections;
  sections.simulationSeconds = 0.004;
  sections.broadphaseSeconds = 0.001;
  sections.contactSeconds = 0.002;
  sections.renderSeconds = 0.003;
  sections.phasesMeasured = true;
  profile.record(0.016, sections);

  CHECK(profile.frame.latest() == doctest::Approx(0.016));
  CHECK(profile.simulation.latest() == doctest::Approx(0.004));
  CHECK(profile.broadphase.latest() == doctest::Approx(0.001));
  CHECK(profile.contacts.latest() == doctest::Approx(0.002));
  CHECK(profile.render.latest() == doctest::Approx(0.003));
  CHECK(profile.phasesMeasured);

  // A paused frame measures no parts, but the engine still has them.
  profile.record(0.016, FrameSections{});
  CHECK(profile.phasesMeasured);
  CHECK(profile.frame.size() == 2);

  profile.clear();
  CHECK(profile.frame.size() == 0);
  CHECK(profile.render.size() == 0);
  CHECK_FALSE(profile.phasesMeasured);
}

TEST_CASE("The box engine times its broadphase and contacts; MuJoCo can't") {
  // Two 0.4 m crates stacked inside one 1 m grid cell.
  rubblesim::Object bottom;
  bottom.transform.position = {0.5F, 0.2F, 0.5F};
  bottom.transform.scale = glm::vec3(0.4F);
  rubblesim::Object top = bottom;
  top.transform.position.y = 0.59F; // 1 cm into the bottom one: a contact

  rubblesim::World box;
  box.addObject(bottom);
  box.addObject(top);
  box.step({});
  const std::optional<rubblesim::StepTimings> timings = box.lastStepTimings();
  REQUIRE(timings.has_value());
  CHECK(timings->broadphaseSeconds > 0.0);
  CHECK(timings->contactSeconds > 0.0);
  CHECK(timings->broadphaseSeconds < 0.1); // one small step: well under 0.1 s
  CHECK(timings->contactSeconds < 0.1);
  // They share one cell: the grid hands their pair on once to be checked.
  CHECK(box.frame().candidatePairs == 1);
  CHECK(box.frame().contacts.size() == 1);

  // Moved to straddle the cell borders in x and z, they share 4 cells, and
  // the pair is checked in each: candidates count checks, not distinct pairs.
  rubblesim::World straddling;
  bottom.transform.position = {0.0F, 0.2F, 0.0F};
  top.transform.position = {0.0F, 0.59F, 0.0F};
  straddling.addObject(bottom);
  straddling.addObject(top);
  straddling.step({});
  CHECK(straddling.frame().candidatePairs == 4);
  CHECK(straddling.frame().contacts.size() == 1);

  rubblesim::PhysicsSettings settings;
  settings.engine = rubblesim::PhysicsEngine::Mujoco;
  rubblesim::World mujoco(1.0F / 120.0F, settings);
  mujoco.addObject(bottom);
  mujoco.step({});
  CHECK_FALSE(mujoco.lastStepTimings().has_value());
  CHECK(mujoco.frame().candidatePairs == 0);
}

TEST_CASE("Each step's timings are that step's alone") {
  rubblesim::World world;
  rubblesim::Object crate;
  crate.transform.position = {0.5F, 0.2F, 0.5F};
  crate.transform.scale = glm::vec3(0.4F);
  world.addObject(crate);
  crate.transform.position.y = 0.59F;
  world.addObject(crate);
  // If the timings carried over from step to step, each step's would be at
  // least the one before (time only adds up). Measured alone, they go up and
  // down from step to step.
  int broadphaseDrops = 0;
  int contactDrops = 0;
  world.step({});
  rubblesim::StepTimings previous = *world.lastStepTimings();
  for (int i = 0; i < 200; ++i) {
    world.step({});
    const rubblesim::StepTimings now = *world.lastStepTimings();
    broadphaseDrops += now.broadphaseSeconds < previous.broadphaseSeconds;
    contactDrops += now.contactSeconds < previous.contactSeconds;
    previous = now;
  }
  CHECK(broadphaseDrops > 0);
  CHECK(contactDrops > 0);
}

TEST_CASE("Timing a step doesn't change what it does") {
  // Two worlds stepped the same way end the same, however long each step
  // happened to take: the timings are only measured, never used.
  auto build = [] {
    rubblesim::World world;
    for (int i = 0; i < 4; ++i) {
      rubblesim::Object crate;
      crate.transform.position = {0.3F * static_cast<float>(i),
                                  0.5F + 0.6F * static_cast<float>(i), 0.0F};
      crate.transform.scale = glm::vec3(0.5F);
      world.addObject(crate);
    }
    return world;
  };
  rubblesim::World first = build();
  rubblesim::World second = build();
  for (int i = 0; i < 120; ++i) {
    first.step({});
    second.step({});
    if (i % 10 == 0) {
      std::this_thread::sleep_for(std::chrono::microseconds(100));
    }
  }
  for (std::size_t i = 0; i < first.objects().size(); ++i) {
    CHECK(first.objects()[i].transform.position ==
          second.objects()[i].transform.position);
  }
}
