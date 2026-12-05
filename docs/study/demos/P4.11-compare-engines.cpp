// P4.11: the same scenes and drive through both engines; prints a table.
#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"
#include <chrono>
#include <cstdio>
#include <glm/geometric.hpp>
#include <set>
#include <string>
using namespace rubblesim;
struct Result {
  double firstHit = -1, settled = -1, meanMove = 0, maxMove = 0, pileTop = 0,
         peakStrength = 0, usPerTick = 0;
  int peakContacts = 0, contactTicks = 0, endContacts = 0, pairs = 0;
};
glm::vec2 drive(int t) {
  return t < 60    ? glm::vec2(0, -1)
         : t < 150 ? glm::vec2(1, 0)
         : t < 240 ? glm::vec2(0, -1)
                   : glm::vec2(0, 0);
}
Result runOnce(const char *file, PhysicsEngine engine, std::uint64_t seed) {
  Scenario sc = loadScenario(file);
  sc.engine = engine;
  sc.seed = seed;
  World world = buildScene(sc).world;
  std::vector<glm::vec3> start;
  for (auto &o : world.objects())
    start.push_back(o.transform.position);
  const std::uint32_t pusher = world.state().pusher->objectId;
  Result r;
  std::set<std::pair<int, int>> pairs;
  int settled = -1;
  const int total = 30 * 120;
  auto t0 = std::chrono::steady_clock::now();
  for (int tick = 0; tick < total; ++tick) {
    InputCommand c;
    c.pusherMove = drive(tick);
    world.step(c);
    auto recs = world.contactRecords();
    for (auto &rec : recs) {
      if (r.firstHit < 0 && (rec.first == pusher || rec.second == pusher))
        r.firstHit = tick / 120.0;
      r.peakStrength = std::max(r.peakStrength, (double)rec.strength);
      pairs.insert({(int)rec.first, (int)rec.second});
    }
    r.peakContacts = std::max(r.peakContacts, (int)recs.size());
    r.contactTicks += recs.size();
    r.endContacts = recs.size();
    bool all = true;
    for (auto &o : world.objects())
      all = all && (o.isStatic || o.isKinematic || o.isSleeping);
    if (r.firstHit >= 0 && all && settled < 0)
      settled = tick;
    else if (!all)
      settled = -1;
  }
  r.usPerTick = std::chrono::duration<double, std::micro>(
                    std::chrono::steady_clock::now() - t0)
                    .count() /
                total;
  r.settled = settled < 0 ? -1 : (settled + 1) / 120.0 - r.firstHit;
  r.pairs = pairs.size();
  int n = 0;
  for (auto &o : world.objects()) {
    if (o.isStatic || o.isKinematic)
      continue;
    glm::vec3 d = o.transform.position - start[o.id];
    d.y = 0;
    r.meanMove += glm::length(d);
    r.maxMove = std::max(r.maxMove, (double)glm::length(d));
    r.pileTop = std::max(r.pileTop, (double)o.bounds.max.y);
    ++n;
  }
  r.meanMove /= n;
  return r;
}
void print(const char *name, const Result &r) {
  std::printf(
      "| %s | %.2f | %.2f | %.2f | %.2f | %d | %d | %d | %d | %.0f | %.0f |\n",
      name, r.settled, r.meanMove, r.maxMove, r.pileTop, r.peakContacts,
      r.contactTicks, r.endContacts, r.pairs, r.peakStrength, r.usPerTick);
}
int main() {
  std::printf("| run | settles after hit (s) | mean move (m) | max move (m) | "
              "pile top (m) | most contacts at once | contact records in 30 s "
              "| contacts at rest | pairs that touched | hardest hit (N s) | "
              "us/tick |\n|---|---|---|---|---|---|---|---|---|---|---|\n");
  for (auto e : {PhysicsEngine::Box, PhysicsEngine::Mujoco})
    print(e == PhysicsEngine::Box ? "stack, box" : "stack, MuJoCo",
          runOnce("configs/stack_test.json", e, 1));
  for (auto e : {PhysicsEngine::Box, PhysicsEngine::Mujoco})
    for (int seed = 1; seed <= 5; ++seed) {
      char n[64];
      std::snprintf(n, sizeof n, "doorway %d, %s", seed,
                    e == PhysicsEngine::Box ? "box" : "MuJoCo");
      print(n, runOnce("configs/blocked_doorway.json", e, seed));
    }
}
