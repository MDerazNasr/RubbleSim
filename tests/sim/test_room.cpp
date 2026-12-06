#include "rubblesim/sim/SceneBuilder.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>

#include <string>

using rubblesim::parseScenario;
using rubblesim::Scene;

namespace {

const char *kRoom = R"({"name": "Room", "seed": 1,
  "arena": { "width": 8, "depth": 6, "wall_height": 2, "wall_thickness": 0.2 },
  "room": {
    "floor": "room/floor.png", "wall": "room/wall.png", "tile_metres": 0.5,
    "cutaway": "south", "cutaway_height": 0.3,
    "pictures": [
      { "texture": "room/window.png", "wall": "north", "along": -1, "height": 1.2,
        "size": [1.5, 1] },
      { "texture": "room/door.png", "wall": "east", "along": 2, "height": 0.9,
        "size": [1, 1.8] }
    ],
    "furniture": [
      { "texture": "room/bookshelf.png", "wall": "north", "along": 2, "size": [1, 1.2, 0.4] },
      { "texture": "room/cabinet.png", "wall": "west", "along": -1, "size": [1.2, 0.8, 0.5] },
      { "texture": "room/drawers.png", "wall": "south", "along": 0, "size": [1, 0.7, 0.4] },
      { "texture": "room/drawers.png", "wall": "east", "along": -1, "size": [1, 0.7, 0.4] }
    ],
    "rug": { "texture": "room/rug.png", "centre": [0.5, 1], "size": [2, 1.5] }
  }})";

// The way a box's front (+z) faces after its turn.
glm::vec3 frontOf(const rubblesim::Object &object) {
  return object.transform.rotation * glm::vec3(0.0F, 0.0F, 1.0F);
}

bool near(const glm::vec3 &a, const glm::vec3 &b) {
  return glm::length(a - b) < 1e-4F;
}

} // namespace

TEST_CASE("A room textures the floor and walls, repeating") {
  const Scene scene = rubblesim::buildScene(parseScenario(kRoom, "room.json"));
  CHECK(scene.textures.at(0) == "room/floor.png");
  CHECK(scene.tileMetres.at(0) == 0.5F);
  CHECK(scene.colors.at(0) == glm::vec3(1.0F)); // untinted
  for (std::size_t id = 1; id <= 4; ++id) {
    CHECK(scene.textures.at(id) == "room/wall.png");
    CHECK(scene.tileMetres.at(id) == 0.5F);
  }
}

TEST_CASE("The cutaway wall is cut down; the others stand full height") {
  const Scene scene = rubblesim::buildScene(parseScenario(kRoom, "room.json"));
  const auto &objects = scene.world.objects();
  // Walls 1 to 4: north, south, west, east.
  CHECK(objects[1].transform.scale.y == 2.0F);
  CHECK(objects[2].transform.scale.y == doctest::Approx(0.3F));
  CHECK(objects[2].bounds.max.y == doctest::Approx(0.3F)); // on the floor
  CHECK(objects[2].transform.position.z > 0.0F);           // south is +z
  CHECK(objects[3].transform.scale.y == 2.0F);
  CHECK(objects[4].transform.scale.y == 2.0F);
}

TEST_CASE("Furniture stands against its wall, inside, facing the room") {
  const Scene scene = rubblesim::buildScene(parseScenario(kRoom, "room.json"));
  const auto &objects = scene.world.objects();
  REQUIRE(objects.size() == 5 + 4);
  // The bookshelf: north wall (inside surface at z = -3.01), 2 m along x.
  const rubblesim::Object &shelf = objects[5];
  CHECK(shelf.isStatic);
  CHECK(scene.textures.at(5) == "room/bookshelf.png");
  CHECK(shelf.transform.position.x == doctest::Approx(2.0F));
  CHECK(shelf.bounds.min.z == doctest::Approx(-3.01F));
  CHECK(shelf.bounds.min.y == doctest::Approx(0.0F)); // on the floor
  CHECK(near(frontOf(shelf), {0, 0, 1}));             // facing south, in
  // The cabinet: west wall (x = -4.01), 1 m towards -z, facing east.
  const rubblesim::Object &cabinet = objects[6];
  CHECK(cabinet.bounds.min.x == doctest::Approx(-4.01F));
  CHECK(cabinet.transform.position.z == doctest::Approx(-1.0F));
  CHECK(near(frontOf(cabinet), {1, 0, 0}));
  // Its depth now runs along x: 0.5 m out from the wall.
  CHECK(cabinet.bounds.max.x - cabinet.bounds.min.x ==
        doctest::Approx(0.5F).epsilon(0.001));
  // The south one faces north, the east one west.
  CHECK(objects[7].bounds.max.z == doctest::Approx(3.01F));
  CHECK(near(frontOf(objects[7]), {0, 0, -1}));
  CHECK(objects[8].bounds.max.x == doctest::Approx(4.01F));
  CHECK(near(frontOf(objects[8]), {-1, 0, 0}));
}

TEST_CASE("Pictures hang just off their wall facing in; the rug lies flat") {
  const Scene scene = rubblesim::buildScene(parseScenario(kRoom, "room.json"));
  REQUIRE(scene.decals.size() == 3);
  const auto &window = scene.decals[0];
  CHECK(window.texture == "room/window.png");
  CHECK(window.transform.position.z == doctest::Approx(-3.005F)); // 5 mm off
  CHECK(window.transform.position.x == doctest::Approx(-1.0F));
  CHECK(window.transform.position.y == doctest::Approx(1.2F));
  CHECK(window.transform.scale == glm::vec3(1.5F, 1.0F, 1.0F));
  CHECK(near(window.transform.rotation * glm::vec3(0, 0, 1), {0, 0, 1}));
  const auto &door = scene.decals[1];
  CHECK(door.transform.position.x == doctest::Approx(4.005F));
  CHECK(door.transform.position.z == doctest::Approx(2.0F));
  CHECK(near(door.transform.rotation * glm::vec3(0, 0, 1), {-1, 0, 0}));
  const auto &rug = scene.decals[2];
  CHECK(rug.transform.position == glm::vec3(0.5F, 0.002F, 1.0F));
  // Facing up, with the picture's top towards the north wall (-z).
  CHECK(near(rug.transform.rotation * glm::vec3(0, 0, 1), {0, 1, 0}));
  CHECK(near(rug.transform.rotation * glm::vec3(0, 1, 0), {0, 0, -1}));
  // Drawing only: not in the world.
  CHECK(scene.world.objects().size() == 9);
}

TEST_CASE("Random objects keep clear of the furniture") {
  std::string text = kRoom;
  text.insert(text.rfind('}'),
              R"(, "random_objects": { "count": [14, 14],
                  "area": { "min": [-4, -3], "max": [4, 3] } })");
  for (std::uint64_t seed = 1; seed <= 20; ++seed) {
    rubblesim::Scenario scenario = parseScenario(text, "room.json");
    scenario.seed = seed;
    const Scene scene = rubblesim::buildScene(scenario);
    const auto &objects = scene.world.objects();
    for (std::size_t furniture = 5; furniture < 9; ++furniture) {
      for (std::size_t other = 9; other < objects.size(); ++other) {
        CAPTURE(seed);
        CHECK_FALSE(rubblesim::overlaps(objects[furniture].bounds,
                                        objects[other].bounds));
      }
    }
  }
}

TEST_CASE("Room mistakes are named") {
  const auto error = [](const std::string &room) {
    try {
      parseScenario(R"({"name": "x", "room": )" + room + "}", "r.json");
    } catch (const rubblesim::ScenarioError &e) {
      return std::string(e.what());
    }
    return std::string();
  };
  CHECK(
      error(
          R"({"pictures": [{"texture": "a.png", "wall": "up", "size": [1, 1]}]})") ==
      "r.json: /room/pictures/0/wall: expected \"north\", \"south\", \"west\" "
      "or \"east\", got \"up\"");
  CHECK(error(R"({"furniture": [{"texture": "a.png", "wall": "north"}]})") ==
        "r.json: /room/furniture/0: needs \"size\"");
  CHECK(error(R"({"carpet": {}})").find("/room/carpet: unknown setting") !=
        std::string::npos);
  CHECK(error(R"({"tile_metres": 0})").find("/room/tile_metres") !=
        std::string::npos);
}
