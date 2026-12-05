// P6.7: how long a jump along the timeline takes, with keyframes every 120
// ticks versus replaying from tick 0, on both engines (the doorway, 600
// ticks). Prints CSV: engine,target,ms_keyframes,ms_from_start.
// Built against build/librubblesim_core.a; see the P6.7 lesson.
#include "rubblesim/replay/Player.h"
#include "rubblesim/replay/Timeline.h"
#include "rubblesim/sim/SceneBuilder.h"

#include <chrono>
#include <cstdio>

using namespace rubblesim;

int main() {
  for (const PhysicsEngine engine :
       {PhysicsEngine::Box, PhysicsEngine::Mujoco}) {
    Scenario scenario = loadScenario("configs/blocked_doorway.json");
    scenario.engine = engine;
    const World start = buildScene(scenario).world;
    ReplayInput commands({{{{0.0F, -1.0F}}, 200}, {{{0.7F, -0.7F}}, 400}});

    // Play the whole replay once, keeping keyframes, then jump backwards
    // from the end to each target.
    World world = start;
    KeyframeStore keyframes(120);
    keyframes.capture(world);
    seekTo(world, 600, keyframes, commands);
    for (std::uint64_t target = 0; target <= 600; target += 10) {
      world = start; // make it a backwards jump: start from the end each time
      seekTo(world, 600, keyframes, commands);
      auto t0 = std::chrono::steady_clock::now();
      seekTo(world, target, keyframes, commands);
      auto t1 = std::chrono::steady_clock::now();
      // Without keyframes: from the start every time.
      World plain = start;
      while (plain.tick() < target) {
        plain.step(commands.commandFor(plain.tick()));
      }
      auto t2 = std::chrono::steady_clock::now();
      std::printf("%s,%llu,%.3f,%.3f\n",
                  engine == PhysicsEngine::Box ? "box" : "mujoco",
                  static_cast<unsigned long long>(target),
                  std::chrono::duration<double, std::milli>(t1 - t0).count(),
                  std::chrono::duration<double, std::milli>(t2 - t1).count());
    }
  }
}
