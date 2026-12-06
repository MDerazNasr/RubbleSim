// P5.8: recent positions of moving objects, and the trail lines.
#include "rubblesim/rendering/DebugOverlays.h"
#include "rubblesim/rendering/TrajectoryTrails.h"

#include <doctest/doctest.h>

#include <vector>

using rubblesim::DebugLines;
using rubblesim::FrameSnapshot;
using rubblesim::Object;
using rubblesim::TrajectoryTrails;

namespace {

// A frame at `tick` showing `objects`.
FrameSnapshot frameAt(std::uint64_t tick, const std::vector<Object> &objects) {
  FrameSnapshot frame;
  frame.tick = tick;
  frame.objects = objects;
  return frame;
}

// One loose object moving 1 cm along x per tick, plus a wall, a sleeper and
// the pusher.
std::vector<Object> sceneAt(std::uint64_t tick) {
  std::vector<Object> objects(4);
  for (std::uint32_t id = 0; id < 4; ++id) {
    objects[id].id = id;
  }
  objects[0].transform.position = {0.01F * static_cast<float>(tick), 0, 0};
  objects[1].isStatic = true;
  objects[2].isSleeping = true;
  objects[3].isKinematic = true;
  objects[3].transform.position = {0, 0, 0.01F * static_cast<float>(tick)};
  return objects;
}

void recordTicks(TrajectoryTrails &trails, std::uint64_t from,
                 std::uint64_t to) {
  for (std::uint64_t tick = from; tick <= to; ++tick) {
    const auto objects = sceneAt(tick);
    trails.record(frameAt(tick, objects));
  }
}

} // namespace

TEST_CASE("Trails sample moving objects every few ticks, whatever the frame "
          "rate") {
  TrajectoryTrails everyTick;
  recordTicks(everyTick, 0, 20);
  // Every 4 ticks: 0, 4, 8, 12, 16, 20.
  const auto &trail = everyTick.trailOf(0);
  REQUIRE(trail.size() == 6);
  CHECK(trail[0].tick == 0);
  CHECK(trail[5].tick == 20);
  CHECK(trail[5].position.x == doctest::Approx(0.2F));
  // The pusher moves too; the wall and the sleeper don't.
  CHECK(everyTick.trailOf(3).size() == 6);
  CHECK(everyTick.trailOf(1).empty());
  CHECK(everyTick.trailOf(2).empty());
  CHECK(everyTick.trailOf(99).empty()); // no such object

  // Frames 2 ticks apart (two steps a frame) give the same samples.
  TrajectoryTrails everyOtherTick;
  for (std::uint64_t tick = 0; tick <= 20; tick += 2) {
    const auto objects = sceneAt(tick);
    everyOtherTick.record(frameAt(tick, objects));
  }
  REQUIRE(everyOtherTick.trailOf(0).size() == 6);
  for (std::size_t i = 0; i < 6; ++i) {
    CHECK(everyOtherTick.trailOf(0)[i].tick == trail[i].tick);
  }
}

TEST_CASE("Trails forget samples older than the window") {
  TrajectoryTrails trails;
  recordTicks(trails, 0, 400);
  const auto &trail = trails.trailOf(0);
  REQUIRE_FALSE(trail.empty());
  CHECK(trail.back().tick == 400);
  CHECK(trail.front().tick >= 400 - TrajectoryTrails::kWindowTicks);
  CHECK(trail.size() ==
        TrajectoryTrails::kWindowTicks / TrajectoryTrails::kSampleTicks + 1);
}

TEST_CASE("A reset (time going backwards) starts the trails again") {
  TrajectoryTrails trails;
  recordTicks(trails, 0, 40);
  REQUIRE(trails.trailOf(0).size() == 11);
  recordTicks(trails, 0, 0);
  REQUIRE(trails.trailOf(0).size() == 1);
  CHECK(trails.trailOf(0)[0].tick == 0);
  trails.clear();
  CHECK(trails.trailOf(0).empty());
}

TEST_CASE("Trail lines join the samples and fade with age") {
  TrajectoryTrails trails;
  recordTicks(trails, 0, 240);
  DebugLines lines;
  rubblesim::addTrails(lines, trails, 4);
  // Two moving objects, 61 samples each: 60 segments each.
  CHECK(lines.data(rubblesim::DebugLayer::OnTop).empty());
  const auto &v = lines.data();
  REQUIRE(v.size() == 2 * 60 * 2);
  // Joined: each segment starts where the last one ended.
  for (std::size_t i = 2; i < 120; i += 2) {
    CHECK(v[i].position == v[i - 1].position);
  }
  // Newest segment (the last of object 0's) is the bright colour, the
  // oldest is nearly the dim one, and brightness grows along the trail.
  CHECK(v[119].color == rubblesim::debugColor::kTrail);
  CHECK(glm::distance(v[0].color, rubblesim::debugColor::kTrailOld) < 0.05F);
  for (std::size_t i = 2; i < 120; i += 2) {
    CHECK(v[i].color.r >= v[i - 2].color.r);
  }
}
