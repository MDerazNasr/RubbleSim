// P7.15: a scenario run's measurements.
#include "rubblesim/sim/RunMetrics.h"

#include <doctest/doctest.h>

#include <vector>

using rubblesim::Contact;
using rubblesim::Object;
using rubblesim::RunMetrics;

namespace {

// Five objects: 0 the floor (static), 1 the pusher, 2 to 4 free crates.
std::vector<Object> scene() {
  std::vector<Object> objects(5);
  for (std::uint32_t i = 0; i < objects.size(); ++i) {
    objects[i].id = i;
    objects[i].transform.position = {static_cast<float>(i), 0.25F, 0.0F};
  }
  objects[0].isStatic = true;
  objects[1].isKinematic = true;
  return objects;
}

Contact touching(std::uint32_t a, std::uint32_t b) {
  Contact contact;
  contact.first = a;
  contact.second = b;
  return contact;
}

} // namespace

TEST_CASE("Touching pairs count once, and free pairs make the graph") {
  const std::vector<Object> objects = scene();
  // MuJoCo reports a crate on the floor at several points: one pair.
  const std::vector<Contact> contacts{
      touching(0, 2), touching(0, 2), touching(0, 3), touching(2, 3),
      touching(3, 2), touching(1, 4), touching(3, 4)};
  const rubblesim::PairCounts pairs = rubblesim::countPairs(objects, contacts);
  CHECK(pairs.all == 5);         // 0-2, 0-3, 2-3, 1-4, 3-4
  CHECK(pairs.betweenFree == 2); // 2-3 and 3-4
  CHECK(rubblesim::countPairs(objects, {}).all == 0);
}

TEST_CASE("Graph density: links over every possible link") {
  CHECK(rubblesim::graphDensity(0, 0) == 0.0);
  CHECK(rubblesim::graphDensity(0, 1) == 0.0);
  CHECK(rubblesim::graphDensity(3, 3) == doctest::Approx(1.0));
  CHECK(rubblesim::graphDensity(1, 4) == doctest::Approx(1.0 / 6.0));
  CHECK(rubblesim::graphDensity(10, 18) == doctest::Approx(10.0 / 153.0));
}

TEST_CASE("Run metrics: counts, the peak, displacement, the report") {
  std::vector<Object> objects = scene();
  RunMetrics metrics;
  metrics.record(objects, {}, 0.0);
  CHECK(metrics.freeCount() == 3);
  CHECK(metrics.staticCount() == 1);

  metrics.record(objects, std::vector<Contact>{touching(2, 3)}, 1.0);
  const std::vector<Contact> busy{touching(0, 2), touching(2, 3),
                                  touching(3, 4)};
  metrics.record(objects, busy, 1.5);
  metrics.record(objects, busy, 2.0); // as many again: the peak stays at 1.5
  CHECK(metrics.peakPairs() == 3);
  CHECK(metrics.peakSeconds() == doctest::Approx(1.5));

  // Crate 2 is pushed 3 m along z, crate 4 0.5 m up and 1.2 m along x; the
  // pusher's own travel doesn't count.
  objects[2].transform.position.z += 3.0F;
  objects[4].transform.position += glm::vec3(1.2F, 0.5F, 0.0F);
  objects[1].transform.position.z -= 10.0F;
  metrics.record(objects, std::vector<Contact>{touching(2, 3)}, 3.0);
  const RunMetrics::Displacement moved = metrics.displacement();
  CHECK(moved.most == doctest::Approx(3.0));
  CHECK(moved.mostId == 2);
  CHECK(moved.total == doctest::Approx(3.0 + 1.3)); // 0.5-1.2-1.3 triangle
  CHECK(moved.mean == doctest::Approx(4.3 / 3.0));
  CHECK(metrics.pairsNow().all == 1);

  const auto lines = metrics.describe();
  REQUIRE(lines.size() == 4);
  CHECK(lines[0] == "metrics    objects 3 free, 1 static (and the robot)");
  CHECK(lines[1] == "metrics    contacts 1 pairs now, peak 3 at 1.50 s");
  CHECK(lines[2] == "metrics    moved 4.30 m in all, 1.43 m each on average, "
                    "most 3.00 m (object 2)");
  CHECK(lines[3] == "metrics    contact graph 1 links among 3 free objects: "
                    "density 0.333, 0.67 links each");

  metrics.reset();
  metrics.record(objects, {}, 3.1); // a new start: nothing has moved
  CHECK(metrics.displacement().total == 0.0);
  CHECK(metrics.peakPairs() == 0);
}
