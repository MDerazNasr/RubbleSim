#include "rubblesim/sim/Scenario.h"

#include <nlohmann/json.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <initializer_list>
#include <limits>
#include <sstream>

namespace rubblesim {

namespace {

using nlohmann::json;

// Errors found while reading carry only the location; parseScenario adds the
// file name.
[[noreturn]] void fail(const std::string &where, const std::string &message) {
  throw ScenarioError(where + ": " + message);
}

std::string describe(const json &value) {
  if (value.is_null()) {
    return "null";
  }
  return std::string(value.type_name()) + " " + value.dump();
}

// Checks that `node` is an object holding only the allowed keys. Unknown keys
// are errors, so a typo such as "gravty" is caught instead of silently ignored.
void checkObject(const json &node, const std::string &where,
                 std::initializer_list<std::string_view> allowed) {
  if (!node.is_object()) {
    fail(where.empty() ? "/" : where,
         "expected an object { ... }, got " + describe(node));
  }
  for (const auto &item : node.items()) {
    bool known = false;
    for (const std::string_view key : allowed) {
      known = known || item.key() == key;
    }
    if (!known) {
      std::string list;
      for (const std::string_view key : allowed) {
        list += (list.empty() ? "" : ", ") + std::string(key);
      }
      fail(where + "/" + item.key(), "unknown setting (allowed: " + list + ")");
    }
  }
}

float number(const json &value, const std::string &where, float min,
             float max) {
  if (!value.is_number()) {
    fail(where, "expected a number, got " + describe(value));
  }
  const double result = value.get<double>();
  if (result < min || result > max) {
    std::ostringstream range;
    range << "must be between " << min << " and " << max << ", got " << result;
    fail(where, range.str());
  }
  return static_cast<float>(result);
}

constexpr float kHuge = std::numeric_limits<float>::max();

// Reads parent[key] into `out` if present, checked against [min, max].
void read(const json &parent, const char *key, const std::string &where,
          float &out, float min = -kHuge, float max = kHuge) {
  if (parent.contains(key)) {
    out = number(parent.at(key), where + "/" + key, min, max);
  }
}

template <int N>
glm::vec<N, float> vector(const json &value, const std::string &where,
                          float min = -kHuge, float max = kHuge) {
  if (!value.is_array() || value.size() != N) {
    fail(where, "expected " + std::to_string(N) + " numbers [..], got " +
                    describe(value));
  }
  glm::vec<N, float> result{};
  for (int i = 0; i < N; ++i) {
    result[i] = number(value[i], where + "/" + std::to_string(i), min, max);
  }
  return result;
}

template <int N>
void read(const json &parent, const char *key, const std::string &where,
          glm::vec<N, float> &out, float min = -kHuge, float max = kHuge) {
  if (parent.contains(key)) {
    out = vector<N>(parent.at(key), where + "/" + key, min, max);
  }
}

void read(const json &parent, const char *key, const std::string &where,
          bool &out) {
  if (parent.contains(key)) {
    const json &value = parent.at(key);
    if (!value.is_boolean()) {
      fail(where + "/" + key, "expected true or false, got " + describe(value));
    }
    out = value.get<bool>();
  }
}

void read(const json &parent, const char *key, const std::string &where,
          std::string &out) {
  if (parent.contains(key)) {
    const json &value = parent.at(key);
    if (!value.is_string()) {
      fail(where + "/" + key, "expected text \"...\", got " + describe(value));
    }
    out = value.get<std::string>();
  }
}

void readWhole(const json &parent, const char *key, const std::string &where,
               std::int64_t &out, std::int64_t min, std::int64_t max) {
  if (parent.contains(key)) {
    const json &value = parent.at(key);
    if (!value.is_number_integer()) {
      fail(where + "/" + key,
           "expected a whole number, got " + describe(value));
    }
    const std::int64_t result = value.get<std::int64_t>();
    if (result < min || result > max) {
      fail(where + "/" + key, "must be between " + std::to_string(min) +
                                  " and " + std::to_string(max) + ", got " +
                                  std::to_string(result));
    }
    out = result;
  }
}

// The path of the file's top level, for arrayAt and error messages. A named
// string, not "": GCC warns that a reference returned while a temporary
// string argument exists may dangle (it can't, but the warning is on).
const std::string kTopLevel;

const json &arrayAt(const json &parent, const char *key,
                    const std::string &where) {
  const json &value = parent.at(key);
  if (!value.is_array()) {
    fail(where + "/" + key, "expected a list [ ... ], got " + describe(value));
  }
  return value;
}

glm::vec3 degreesToRadians(const glm::vec3 &degrees) {
  return degrees * (glm::pi<float>() / 180.0F);
}

constexpr float kMinSize = 0.01F; // 1 cm: anything smaller is a mistake

ArenaSpec readArena(const json &node, const std::string &where) {
  checkObject(node, where, {"width", "depth", "wall_height", "wall_thickness"});
  ArenaSpec arena;
  read(node, "width", where, arena.width, 1.0F, 1000.0F);
  read(node, "depth", where, arena.depth, 1.0F, 1000.0F);
  read(node, "wall_height", where, arena.wallHeight, kMinSize, 100.0F);
  read(node, "wall_thickness", where, arena.wallThickness, kMinSize, 10.0F);
  return arena;
}

PusherSpec readPusher(const json &node, const std::string &where) {
  checkObject(
      node, where,
      {"position", "width", "height", "thickness", "max_speed", "robot"});
  PusherSpec pusher;
  read(node, "position", where, pusher.position);
  read(node, "width", where, pusher.width, kMinSize, 100.0F);
  read(node, "height", where, pusher.height, kMinSize, 100.0F);
  read(node, "thickness", where, pusher.thickness, kMinSize, 100.0F);
  read(node, "max_speed", where, pusher.maxSpeed, 0.0F, 100.0F);
  read(node, "robot", where, pusher.robot);
  return pusher;
}

Shape readShape(const json &node, const std::string &where) {
  std::string name;
  read(node, "shape", where, name);
  if (name == "box") {
    return Shape::Box;
  }
  if (name == "cylinder") {
    return Shape::Cylinder;
  }
  if (name == "sphere") {
    return Shape::Sphere;
  }
  if (name == "capsule") {
    return Shape::Capsule;
  }
  fail(where + "/shape", "expected \"box\", \"cylinder\", \"sphere\" or "
                         "\"capsule\", got \"" +
                             name + "\"");
}

// Round shapes must really be round: the same diameter across x and z, and a
// ball the same in all three. A capsule's length includes its two rounded
// ends, so it can't be shorter than its diameter.
void checkShapeSize(Shape shape, const glm::vec3 &size,
                    const std::string &where) {
  const bool round = size.x == size.z;
  switch (shape) {
  case Shape::Box:
    return;
  case Shape::Cylinder:
    if (!round) {
      fail(where + "/size", "a cylinder is round: its first and third sizes "
                            "(the diameter) must be equal");
    }
    return;
  case Shape::Sphere:
    if (!round || size.y != size.x) {
      fail(where + "/size",
           "a sphere's three sizes (its diameter) must be equal");
    }
    return;
  case Shape::Capsule:
    if (!round) {
      fail(where + "/size", "a capsule is round: its first and third sizes "
                            "(the diameter) must be equal");
    }
    if (size.y < size.x) {
      fail(where + "/size", "a capsule's length (second size) includes its "
                            "rounded ends, so it can't be less than its "
                            "diameter");
    }
    return;
  }
}

PhysicsEngine readEngine(const json &node) {
  std::string name;
  read(node, "physics", "", name);
  if (name == "box") {
    return PhysicsEngine::Box;
  }
  if (name == "mujoco") {
    return PhysicsEngine::Mujoco;
  }
  fail("/physics", "expected \"box\" or \"mujoco\", got \"" + name + "\"");
}

const ObjectCatalogue &catalogueOrDefault(const ObjectCatalogue *catalogue) {
  return catalogue != nullptr ? *catalogue : defaultCatalogue();
}

// The kinds a list of names names, each looked up; every kind if empty.
std::vector<ObjectKind> kindsNamed(const json &node, const std::string &where,
                                   const ObjectCatalogue &catalogue) {
  if (!node.contains("kinds")) {
    return catalogue.kinds;
  }
  std::vector<ObjectKind> kinds;
  const json &list = arrayAt(node, "kinds", where);
  for (std::size_t i = 0; i < list.size(); ++i) {
    const std::string at = where + "/kinds/" + std::to_string(i);
    if (!list[i].is_string()) {
      fail(at, "expected a kind's name, got " + describe(list[i]));
    }
    const ObjectKind *kind = catalogue.find(list[i].get<std::string>());
    if (kind == nullptr) {
      fail(at, "no kind \"" + list[i].get<std::string>() + "\"");
    }
    kinds.push_back(*kind);
  }
  if (kinds.empty()) {
    fail(where + "/kinds", "list at least one kind (or leave it out for all)");
  }
  return kinds;
}

RandomObjectsRule readRandomObjects(const json &node, const std::string &where,
                                    const ObjectCatalogue &catalogue) {
  checkObject(node, where, {"count", "area", "kinds", "max_per_kind"});
  if (!node.contains("count") || !node.contains("area")) {
    fail(where, "random objects need a \"count\" [min, max] and an "
                "\"area\"");
  }
  RandomObjectsRule rule;
  const glm::vec2 count =
      vector<2>(node.at("count"), where + "/count", 0.0F, 500.0F);
  rule.minCount = static_cast<int>(count.x);
  rule.maxCount = static_cast<int>(count.y);
  if (rule.minCount != count.x || rule.maxCount != count.y ||
      rule.minCount > rule.maxCount) {
    fail(where + "/count", "expected two whole numbers [min, max], min <= max");
  }
  const json &area = node.at("area");
  checkObject(area, where + "/area", {"min", "max"});
  read(area, "min", where + "/area", rule.areaMin);
  read(area, "max", where + "/area", rule.areaMax);
  if (rule.areaMin.x >= rule.areaMax.x || rule.areaMin.y >= rule.areaMax.y) {
    fail(where + "/area", "min must be below max in x and z");
  }
  rule.kinds = kindsNamed(node, where, catalogue);
  std::int64_t perKind = rule.maxPerKind;
  readWhole(node, "max_per_kind", where, perKind, 1, 500);
  rule.maxPerKind = static_cast<int>(perKind);
  return rule;
}

Wall readWall(const json &node, const std::string &where) {
  std::string name;
  read(node, "wall", where, name);
  if (name == "north") {
    return Wall::North;
  }
  if (name == "south") {
    return Wall::South;
  }
  if (name == "west") {
    return Wall::West;
  }
  if (name == "east") {
    return Wall::East;
  }
  fail(where + "/wall", "expected \"north\", \"south\", \"west\" or "
                        "\"east\", got \"" +
                            name + "\"");
}

void needs(const json &node, const std::string &where,
           std::initializer_list<const char *> keys) {
  for (const char *key : keys) {
    if (!node.contains(key)) {
      fail(where, std::string("needs \"") + key + "\"");
    }
  }
}

RoomSpec readRoom(const json &node, const std::string &where) {
  checkObject(node, where,
              {"floor", "wall", "tile_metres", "cutaway", "cutaway_height",
               "pictures", "furniture", "rug"});
  RoomSpec room;
  read(node, "floor", where, room.floorTexture);
  read(node, "wall", where, room.wallTexture);
  read(node, "tile_metres", where, room.tileMetres, 0.05F, 100.0F);
  if (node.contains("cutaway")) {
    room.cutaway = readWall(json{{"wall", node.at("cutaway")}}, where);
  }
  read(node, "cutaway_height", where, room.cutawayHeight, 0.02F, 100.0F);
  if (node.contains("pictures")) {
    const json &list = arrayAt(node, "pictures", where);
    for (std::size_t i = 0; i < list.size(); ++i) {
      const std::string at = where + "/pictures/" + std::to_string(i);
      checkObject(list[i], at, {"texture", "wall", "along", "height", "size"});
      needs(list[i], at, {"texture", "wall", "size"});
      WallPicture picture;
      read(list[i], "texture", at, picture.texture);
      picture.wall = readWall(list[i], at);
      read(list[i], "along", at, picture.along);
      read(list[i], "height", at, picture.height, 0.0F, 100.0F);
      read(list[i], "size", at, picture.size, kMinSize, 100.0F);
      room.pictures.push_back(picture);
    }
  }
  if (node.contains("furniture")) {
    const json &list = arrayAt(node, "furniture", where);
    for (std::size_t i = 0; i < list.size(); ++i) {
      const std::string at = where + "/furniture/" + std::to_string(i);
      checkObject(list[i], at, {"texture", "wall", "along", "size"});
      needs(list[i], at, {"texture", "wall", "size"});
      FurnitureSpec piece;
      read(list[i], "texture", at, piece.texture);
      piece.wall = readWall(list[i], at);
      read(list[i], "along", at, piece.along);
      read(list[i], "size", at, piece.size, kMinSize, 100.0F);
      room.furniture.push_back(piece);
    }
  }
  if (node.contains("rug")) {
    const json &rug = node.at("rug");
    const std::string at = where + "/rug";
    checkObject(rug, at, {"texture", "centre", "size"});
    needs(rug, at, {"texture"});
    read(rug, "texture", at, room.rugTexture);
    read(rug, "centre", at, room.rugCentre);
    read(rug, "size", at, room.rugSize, kMinSize, 100.0F);
  }
  return room;
}

// An object given by catalogue kind (P7.4): the kind fills in everything
// physical; the scenario says where, and may turn it, colour it or fix it in
// place. A position of two numbers [x, z] stands it on the floor.
ObjectSpec readKindObject(const json &node, const std::string &where,
                          const ObjectCatalogue *catalogue) {
  checkObject(node, where,
              {"kind", "position", "rotation_degrees", "color", "static"});
  std::string name;
  read(node, "kind", where, name);
  const ObjectKind *kind = catalogueOrDefault(catalogue).find(name);
  if (kind == nullptr) {
    std::string names;
    for (const ObjectKind &k : catalogueOrDefault(catalogue).kinds) {
      names += (names.empty() ? "" : ", ") + k.name;
    }
    fail(where + "/kind", "no kind \"" + name + "\" (kinds: " + names + ")");
  }
  if (!node.contains("position")) {
    fail(where, "an object needs a \"position\"");
  }
  ObjectSpec object = objectOfKind(*kind);
  const json &position = node.at("position");
  if (position.is_array() && position.size() == 2) {
    const glm::vec2 floor = vector<2>(position, where + "/position");
    object.position = {floor.x, kind->size.y / 2.0F, floor.y};
  } else {
    object.position = vector<3>(position, where + "/position");
  }
  glm::vec3 degrees{0.0F, 0.0F, 0.0F};
  read(node, "rotation_degrees", where, degrees, -360.0F, 360.0F);
  object.rotationRadians = degreesToRadians(degrees);
  if (node.contains("color")) {
    object.color = vector<3>(node.at("color"), where + "/color", 0.0F, 1.0F);
  }
  read(node, "static", where, object.isStatic);
  return object;
}

ObjectSpec readObject(const json &node, const std::string &where,
                      const ObjectCatalogue *catalogue) {
  if (node.is_object() && node.contains("kind")) {
    return readKindObject(node, where, catalogue);
  }
  checkObject(node, where,
              {"shape", "position", "rotation_degrees", "size", "mass",
               "density", "friction", "rolling_friction", "restitution",
               "static", "color", "texture"});
  if (!node.contains("shape") || !node.contains("position") ||
      !node.contains("size")) {
    fail(where, "every object needs \"shape\", \"position\" and \"size\"");
  }
  ObjectSpec object;
  object.shape = readShape(node, where);
  read(node, "position", where, object.position);
  glm::vec3 degrees{0.0F, 0.0F, 0.0F};
  read(node, "rotation_degrees", where, degrees, -360.0F, 360.0F);
  object.rotationRadians = degreesToRadians(degrees);
  read(node, "size", where, object.size, kMinSize, 100.0F);
  checkShapeSize(object.shape, object.size, where);
  if (node.contains("mass") && node.contains("density")) {
    fail(where, "give \"mass\" or \"density\", not both");
  }
  read(node, "mass", where, object.mass, 0.001F, 1.0e6F);
  if (node.contains("density")) {
    // From a feather pillow (about 1) to beyond lead (11,340) and gold.
    object.density =
        number(node.at("density"), where + "/density", 1.0F, 25000.0F);
  }
  read(node, "friction", where, object.friction, 0.0F, 2.0F);
  read(node, "rolling_friction", where, object.rollingFriction, 0.0F, 0.1F);
  read(node, "restitution", where, object.restitution, 0.0F, 1.0F);
  read(node, "static", where, object.isStatic);
  if (node.contains("color")) {
    object.color = vector<3>(node.at("color"), where + "/color", 0.0F, 1.0F);
  }
  if (node.contains("texture")) {
    if (!node.at("texture").is_string() ||
        node.at("texture").get<std::string>().empty()) {
      fail(where + "/texture", "expected a texture name");
    }
    object.texture = node.at("texture").get<std::string>();
  }
  return object;
}

GenerationRule readRule(const json &node, const std::string &where) {
  checkObject(node, where, {"kind", "count", "area", "texture"});
  GenerationRule rule;
  read(node, "kind", where, rule.kind);
  if (node.contains("texture")) {
    if (!node.at("texture").is_string() ||
        node.at("texture").get<std::string>().empty()) {
      fail(where + "/texture", "expected a texture name");
    }
    rule.texture = node.at("texture").get<std::string>();
  }
  const std::initializer_list<std::string_view> kinds = {
      "box", "plank", "pipe", "rubble", "crate", "barrier"};
  bool known = false;
  for (const std::string_view kind : kinds) {
    known = known || rule.kind == kind;
  }
  if (!known) {
    fail(where + "/kind", "expected one of box, plank, pipe, rubble, crate, "
                          "barrier, got \"" +
                              rule.kind + "\"");
  }
  std::int64_t count = 0;
  readWhole(node, "count", where, count, 1, 10000);
  rule.count = static_cast<int>(count);
  if (!node.contains("area")) {
    fail(where, "a generation rule needs an \"area\"");
  }
  const json &area = node.at("area");
  checkObject(area, where + "/area", {"min", "max"});
  read(area, "min", where + "/area", rule.areaMin);
  read(area, "max", where + "/area", rule.areaMax);
  if (rule.areaMin.x >= rule.areaMax.x || rule.areaMin.y >= rule.areaMax.y) {
    fail(where + "/area", "min must be below max on both axes");
  }
  return rule;
}

CameraSpec readCamera(const json &node, const std::string &where) {
  checkObject(node, where,
              {"name", "target", "yaw_degrees", "pitch_degrees", "distance"});
  CameraSpec camera;
  read(node, "name", where, camera.name);
  read(node, "target", where, camera.target);
  float yaw = 0.0F;
  float pitch = 30.0F;
  read(node, "yaw_degrees", where, yaw, -360.0F, 360.0F);
  read(node, "pitch_degrees", where, pitch, -89.0F, 89.0F);
  camera.yawRadians = yaw * (glm::pi<float>() / 180.0F);
  camera.pitchRadians = pitch * (glm::pi<float>() / 180.0F);
  read(node, "distance", where, camera.distance, 0.5F, 50.0F);
  return camera;
}

SensorSpec readSensor(const json &node, const std::string &where) {
  checkObject(
      node, where,
      {"position", "look_at", "fov_degrees", "near", "far", "width", "height"});
  SensorSpec sensor;
  read(node, "position", where, sensor.position);
  read(node, "look_at", where, sensor.lookAt);
  read(node, "fov_degrees", where, sensor.verticalFovDegrees, 5.0F, 150.0F);
  read(node, "near", where, sensor.nearMetres, 0.01F, 10.0F);
  read(node, "far", where, sensor.farMetres, 0.5F, 1000.0F);
  std::int64_t width = sensor.width;
  std::int64_t height = sensor.height;
  readWhole(node, "width", where, width, 16, 4096);
  readWhole(node, "height", where, height, 16, 4096);
  sensor.width = static_cast<int>(width);
  sensor.height = static_cast<int>(height);
  if (sensor.farMetres <= sensor.nearMetres) {
    fail(where, "far must be beyond near");
  }
  const glm::vec3 view = sensor.lookAt - sensor.position;
  if (glm::length(view) < 1e-3F) {
    fail(where, "position and look_at must differ");
  }
  // Looking straight up or down leaves "up" in the picture undefined.
  if (glm::length(glm::cross(glm::normalize(view), glm::vec3(0, 1, 0))) <
      1e-3F) {
    fail(where, "the sensor can't look straight up or down; tilt it a little");
  }
  return sensor;
}

PathSpec readPath(const json &node, const std::string &where) {
  checkObject(node, where, {"name", "min", "max"});
  if (!node.contains("min") || !node.contains("max")) {
    fail(where, "a path needs \"min\" and \"max\": its corners [x, z]");
  }
  PathSpec path;
  read(node, "name", where, path.name);
  read(node, "min", where, path.min);
  read(node, "max", where, path.max);
  if (path.min.x >= path.max.x || path.min.y >= path.max.y) {
    fail(where, "min must be below max in x and z");
  }
  return path;
}

std::vector<DriveStep> readDrive(const json &list, const std::string &where) {
  std::vector<DriveStep> drive;
  for (std::size_t i = 0; i < list.size(); ++i) {
    const std::string at = where + "/" + std::to_string(i);
    checkObject(list[i], at, {"at", "move"});
    if (!list[i].contains("at") || !list[i].contains("move")) {
      fail(at, "a drive step needs \"at\" (seconds) and \"move\" [x, z]");
    }
    DriveStep step;
    read(list[i], "at", at, step.seconds, 0.0F, 86400.0F);
    read(list[i], "move", at, step.move, -1.0F, 1.0F);
    if (glm::length(step.move) > 1.0001F) {
      fail(at + "/move", "the move is faster than full speed: keep its "
                         "length at most 1");
    }
    if (!drive.empty() && step.seconds < drive.back().seconds) {
      fail(at + "/at", "steps must be in time order");
    }
    drive.push_back(step);
  }
  return drive;
}

Scenario readScenario(const json &root, const ObjectCatalogue *catalogue) {
  checkObject(root, "", {"name",      "seed",        "steps_per_second",
                         "physics",   "gravity",     "damping",
                         "cell_size", "arena",       "pusher",
                         "objects",   "generate",    "random_objects",
                         "room",      "look",        "path",
                         "drive",     "run_seconds", "sensor",
                         "cameras",   "outputs"});
  Scenario scenario;
  if (!root.contains("name")) {
    fail("/", "a scenario needs a \"name\"");
  }
  read(root, "name", "", scenario.name);

  if (root.contains("seed") && root.at("seed").is_string()) {
    if (root.at("seed").get<std::string>() != "fresh") {
      fail("/seed", "expected a whole number or \"fresh\"");
    }
    scenario.freshSeed = true; // the app picks one each run (P7.5)
  } else {
    std::int64_t seed = 0;
    readWhole(root, "seed", "", seed, 0,
              std::numeric_limits<std::int64_t>::max());
    scenario.seed = static_cast<std::uint64_t>(seed);
  }
  std::int64_t rate = scenario.stepsPerSecond;
  readWhole(root, "steps_per_second", "", rate, 10, 10000);
  scenario.stepsPerSecond = static_cast<int>(rate);

  if (root.contains("physics")) {
    scenario.engine = readEngine(root);
  }
  read(root, "gravity", "", scenario.gravity);
  if (root.contains("damping")) {
    const json &damping = root.at("damping");
    checkObject(damping, "/damping", {"linear", "angular"});
    read(damping, "linear", "/damping", scenario.linearDamping, 0.0F, 1.0F);
    read(damping, "angular", "/damping", scenario.angularDamping, 0.0F, 1.0F);
  }
  read(root, "cell_size", "", scenario.cellSize, 0.05F, 100.0F);

  if (root.contains("arena")) {
    scenario.arena = readArena(root.at("arena"), "/arena");
  }
  if (root.contains("look")) {
    const json &look = root.at("look");
    checkObject(look, "/look", {"pixel_height"});
    std::int64_t rows = 0;
    readWhole(look, "pixel_height", "/look", rows, 0, 4320);
    scenario.pixelHeight = static_cast<int>(rows);
  }
  if (root.contains("room")) {
    scenario.room = readRoom(root.at("room"), "/room");
  }
  if (root.contains("pusher")) {
    scenario.pusher = readPusher(root.at("pusher"), "/pusher");
  }
  if (root.contains("objects")) {
    const json &list = arrayAt(root, "objects", kTopLevel);
    for (std::size_t i = 0; i < list.size(); ++i) {
      scenario.objects.push_back(
          readObject(list[i], "/objects/" + std::to_string(i), catalogue));
    }
  }
  if (root.contains("random_objects")) {
    scenario.randomObjects =
        readRandomObjects(root.at("random_objects"), "/random_objects",
                          catalogueOrDefault(catalogue));
  }
  if (root.contains("generate")) {
    const json &list = arrayAt(root, "generate", kTopLevel);
    for (std::size_t i = 0; i < list.size(); ++i) {
      scenario.generate.push_back(
          readRule(list[i], "/generate/" + std::to_string(i)));
    }
  }
  if (root.contains("path")) {
    scenario.path = readPath(root.at("path"), "/path");
  }
  if (root.contains("drive")) {
    scenario.drive = readDrive(arrayAt(root, "drive", kTopLevel), "/drive");
  }
  if (root.contains("sensor")) {
    scenario.sensor = readSensor(root.at("sensor"), "/sensor");
  }
  if (root.contains("run_seconds")) {
    float seconds = 0.0F;
    read(root, "run_seconds", "", seconds, 0.01F, 3600.0F);
    scenario.runSeconds = seconds;
  }
  if (root.contains("cameras")) {
    const json &list = arrayAt(root, "cameras", kTopLevel);
    for (std::size_t i = 0; i < list.size(); ++i) {
      scenario.cameras.push_back(
          readCamera(list[i], "/cameras/" + std::to_string(i)));
    }
  }
  if (root.contains("outputs")) {
    const json &outputs = root.at("outputs");
    checkObject(outputs, "/outputs", {"directory"});
    read(outputs, "directory", "/outputs", scenario.outputDirectory);
  }
  return scenario;
}

// Comments (// and /* */) are allowed, so files can explain themselves.
json parseJson(std::string_view text, const std::string &source) {
  try {
    return json::parse(text, nullptr, true, true);
  } catch (const json::parse_error &error) {
    // nlohmann's message starts with "[json.exception.parse_error.101] ";
    // the rest says where and what.
    const std::string message = error.what();
    const std::size_t start = message.find("] ");
    throw ScenarioError(
        source + ": not valid JSON: " +
        message.substr(start == std::string::npos ? 0 : start + 2));
  }
}

std::string readFile(const std::filesystem::path &path) {
  std::ifstream file(path);
  if (!file) {
    throw ScenarioError(path.string() + ": can't open the file");
  }
  std::ostringstream text;
  text << file.rdbuf();
  return text.str();
}

ObjectKind readKind(const json &node, const std::string &where) {
  checkObject(node, where,
              {"name", "label", "shape", "size", "mass", "friction",
               "rolling_friction", "restitution", "texture", "colours"});
  for (const char *key : {"name", "shape", "size", "mass", "texture"}) {
    if (!node.contains(key)) {
      fail(where, std::string("every kind needs \"") + key + "\"");
    }
  }
  ObjectKind kind;
  read(node, "name", where, kind.name);
  read(node, "label", where, kind.label);
  if (kind.label.empty()) {
    kind.label = kind.name;
  }
  kind.shape = readShape(node, where);
  read(node, "size", where, kind.size, kMinSize, 100.0F);
  checkShapeSize(kind.shape, kind.size, where);
  read(node, "mass", where, kind.mass, 0.001F, 1.0e6F);
  read(node, "friction", where, kind.friction, 0.0F, 2.0F);
  read(node, "rolling_friction", where, kind.rollingFriction, 0.0F, 0.1F);
  read(node, "restitution", where, kind.restitution, 0.0F, 1.0F);
  read(node, "texture", where, kind.texture);
  if (node.contains("colours")) {
    const json &list = arrayAt(node, "colours", where);
    for (std::size_t i = 0; i < list.size(); ++i) {
      kind.colours.push_back(vector<3>(
          list[i], where + "/colours/" + std::to_string(i), 0.0F, 1.0F));
    }
  }
  return kind;
}

} // namespace

ObjectSpec objectOfKind(const ObjectKind &kind) {
  ObjectSpec object;
  object.kind = kind.name;
  object.shape = kind.shape;
  object.size = kind.size;
  object.position = {0.0F, kind.size.y / 2.0F, 0.0F};
  object.mass = kind.mass;
  object.friction = kind.friction;
  object.rollingFriction = kind.rollingFriction;
  object.restitution = kind.restitution;
  object.texture = kind.texture;
  if (!kind.colours.empty()) {
    object.color = kind.colours.front();
  }
  return object;
}

const ObjectKind *ObjectCatalogue::find(std::string_view name) const {
  for (const ObjectKind &kind : kinds) {
    if (kind.name == name) {
      return &kind;
    }
  }
  return nullptr;
}

ObjectCatalogue parseCatalogue(std::string_view text,
                               std::string_view sourceName) {
  const std::string source(sourceName);
  const json root = parseJson(text, source);
  try {
    checkObject(root, "", {"kinds"});
    if (!root.contains("kinds")) {
      fail("/", "a catalogue needs \"kinds\"");
    }
    ObjectCatalogue catalogue;
    catalogue.sourceJson = std::string(text);
    const json &list = arrayAt(root, "kinds", kTopLevel);
    for (std::size_t i = 0; i < list.size(); ++i) {
      const std::string where = "/kinds/" + std::to_string(i);
      ObjectKind kind = readKind(list[i], where);
      if (catalogue.find(kind.name) != nullptr) {
        fail(where + "/name", "\"" + kind.name + "\" is listed twice");
      }
      catalogue.kinds.push_back(std::move(kind));
    }
    return catalogue;
  } catch (const ScenarioError &error) {
    throw ScenarioError(source + ": " + error.what());
  }
}

ObjectCatalogue loadCatalogue(const std::filesystem::path &path) {
  return parseCatalogue(readFile(path), path.string());
}

const ObjectCatalogue &defaultCatalogue() {
  // Read the first time it's asked for (a function-local static: C++
  // guarantees that happens once, even with threads).
  static const ObjectCatalogue catalogue =
      loadCatalogue(RUBBLESIM_DEFAULT_CATALOGUE);
  return catalogue;
}

Scenario parseScenario(std::string_view text, std::string_view sourceName,
                       const ObjectCatalogue *catalogue) {
  const std::string source(sourceName);
  const json root = parseJson(text, source);
  try {
    return readScenario(root, catalogue);
  } catch (const ScenarioError &error) {
    throw ScenarioError(source + ": " + error.what());
  }
}

Scenario loadScenario(const std::filesystem::path &path,
                      const ObjectCatalogue *catalogue) {
  return parseScenario(readFile(path), path.string(), catalogue);
}

std::optional<std::uint64_t> runTicks(const Scenario &scenario) {
  if (!scenario.runSeconds) {
    return std::nullopt;
  }
  return static_cast<std::uint64_t>(std::llround(
      static_cast<double>(*scenario.runSeconds) * scenario.stepsPerSecond));
}

SensorSpec sensorOf(const Scenario &scenario) {
  if (scenario.sensor) {
    return *scenario.sensor;
  }
  const float size = std::max(scenario.arena.width, scenario.arena.depth);
  SensorSpec sensor;
  sensor.position = {0.0F, 0.8F * size, 0.8F * size};
  sensor.lookAt = {0.0F, 0.0F, 0.0F};
  sensor.farMetres = 3.0F * size;
  return sensor;
}

} // namespace rubblesim
