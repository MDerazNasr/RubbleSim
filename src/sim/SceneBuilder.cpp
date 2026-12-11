#include "rubblesim/sim/SceneBuilder.h"

#include "rubblesim/sim/Generator.h"

#include <glm/gtc/constants.hpp>

#include <optional>
#include <utility>

namespace rubblesim {

namespace {

const glm::vec3 kFloorColor{0.16F, 0.18F, 0.20F};
const glm::vec3 kWallColor{0.34F, 0.36F, 0.40F};
const glm::vec3 kBoxColor{0.85F, 0.45F, 0.20F};
const glm::vec3 kCylinderColor{0.55F, 0.60F, 0.62F};
const glm::vec3 kBallColor{0.90F, 0.88F, 0.82F};
const glm::vec3 kPusherColor{0.95F, 0.75F, 0.15F};

void addStaticBox(Scene &scene, const glm::vec3 &position,
                  const glm::vec3 &size, const glm::vec3 &color) {
  Object object;
  object.transform.position = position;
  object.transform.scale = size;
  object.isStatic = true;
  scene.world.addObject(object);
  scene.colors.push_back(color);
}

// The turn about +y that makes a wall's inside face (local +z) face into the
// room: north's inside faces +z already; south's faces -z; west's +x; east's
// -x. (A turn by a about y takes +z to (sin a, 0, cos a).)
float facingRoom(Wall wall) {
  switch (wall) {
  case Wall::North:
    return 0.0F;
  case Wall::South:
    return glm::pi<float>();
  case Wall::West:
    return glm::half_pi<float>();
  case Wall::East:
    return -glm::half_pi<float>();
  }
  return 0.0F;
}

// A point `out` metres in from a wall's inside surface, `along` along it,
// `up` above the floor.
glm::vec3 againstWall(Wall wall, const ArenaSpec &arena, float along, float up,
                      float out) {
  // The inside surfaces are 1 cm outside the area (see the walls above).
  const float north = -(arena.depth / 2.0F + 0.01F);
  const float west = -(arena.width / 2.0F + 0.01F);
  switch (wall) {
  case Wall::North:
    return {along, up, north + out};
  case Wall::South:
    return {along, up, -north - out};
  case Wall::West:
    return {west + out, up, along};
  case Wall::East:
    return {-west - out, up, along};
  }
  return {};
}

// The room's looks (P7.6): textures that repeat on the floor and walls,
// furniture as static boxes against the walls (facing in), and pictures and
// the rug as drawn-only decals.
void addRoom(Scene &scene, const RoomSpec &room, const ArenaSpec &arena,
             std::vector<Footprint> &occupied) {
  scene.textures.resize(5);
  scene.tileMetres.resize(5, 0.0F);
  if (!room.floorTexture.empty()) {
    scene.textures[0] = room.floorTexture;
    scene.tileMetres[0] = room.tileMetres;
    scene.colors[0] = glm::vec3(1.0F);
  }
  if (!room.wallTexture.empty()) {
    for (std::size_t id = 1; id <= 4; ++id) {
      scene.textures[id] = room.wallTexture;
      scene.tileMetres[id] = room.tileMetres;
      scene.colors[id] = glm::vec3(1.0F);
    }
  }
  for (const FurnitureSpec &piece : room.furniture) {
    const float turn = facingRoom(piece.wall);
    Object object;
    object.transform.position =
        againstWall(piece.wall, arena, piece.along, piece.size.y / 2.0F,
                    piece.size.z / 2.0F);
    object.transform.rotation = rotationFromEulerRadians({0.0F, turn, 0.0F});
    object.transform.scale = piece.size;
    object.isStatic = true;
    scene.world.addObject(object);
    scene.colors.push_back(glm::vec3(1.0F));
    scene.textures.resize(scene.colors.size());
    scene.textures.back() = piece.texture;
    occupied.push_back(
        footprintOf(object.transform.position, {0.0F, turn, 0.0F}, piece.size));
  }
  for (const WallPicture &picture : room.pictures) {
    Scene::Decal decal;
    decal.texture = picture.texture;
    // 5 mm proud of the wall, so it never fights the wall for depth.
    decal.transform.position =
        againstWall(picture.wall, arena, picture.along, picture.height, 0.005F);
    decal.transform.rotation =
        rotationFromEulerRadians({0.0F, facingRoom(picture.wall), 0.0F});
    decal.transform.scale = {picture.size.x, picture.size.y, 1.0F};
    scene.decals.push_back(decal);
  }
  if (!room.rugTexture.empty()) {
    Scene::Decal rug;
    rug.texture = room.rugTexture;
    rug.transform.position = {room.rugCentre.x, 0.002F, room.rugCentre.y};
    // Lying flat, facing up, its picture's top towards the north wall.
    rug.transform.rotation =
        rotationFromEulerRadians({-glm::half_pi<float>(), 0.0F, 0.0F});
    rug.transform.scale = {room.rugSize.x, room.rugSize.y, 1.0F};
    scene.decals.push_back(rug);
  }
}

} // namespace

Scene buildScene(const Scenario &scenario) {
  PhysicsSettings physics;
  physics.engine = scenario.engine;
  physics.gravity = scenario.gravity;
  physics.linearDamping = scenario.linearDamping;
  physics.cellSize = scenario.cellSize;
  Scene scene;
  scene.world =
      World(1.0F / static_cast<float>(scenario.stepsPerSecond), physics);
  const ArenaSpec &arena = scenario.arena;
  const float halfWidth = arena.width / 2.0F;
  const float halfDepth = arena.depth / 2.0F;
  const float thickness = arena.wallThickness;
  // Walls stand 1 cm outside the area so the floor grid's edge lines don't
  // flicker against them; the floor reaches under them. Its top is 1 cm below
  // the grid at y = 0.
  const float wallX = halfWidth + 0.01F + thickness / 2.0F;
  const float wallZ = halfDepth + 0.01F + thickness / 2.0F;

  addStaticBox(
      scene, {0.0F, -0.06F, 0.0F},
      {arena.width + 2.0F * thickness, 0.1F, arena.depth + 2.0F * thickness},
      kFloorColor);
  // Walls in the order north, south, west, east (ids 1 to 4). A room's
  // cutaway wall is cut down so the camera can look in (P7.6).
  const std::optional<RoomSpec> &room = scenario.room;
  const auto heightOf = [&](Wall wall) {
    return room && room->cutaway == wall ? room->cutawayHeight
                                         : arena.wallHeight;
  };
  const float spanX = arena.width + 2.0F * thickness + 0.02F;
  const float spanZ = arena.depth + 0.02F;
  for (const auto &[wall, centre] :
       {std::pair{Wall::North, glm::vec2(0.0F, -wallZ)},
        std::pair{Wall::South, glm::vec2(0.0F, wallZ)},
        std::pair{Wall::West, glm::vec2(-wallX, 0.0F)},
        std::pair{Wall::East, glm::vec2(wallX, 0.0F)}}) {
    const float height = heightOf(wall);
    const bool acrossX = wall == Wall::North || wall == Wall::South;
    addStaticBox(scene, {centre.x, height / 2.0F, centre.y},
                 acrossX ? glm::vec3(spanX, height, thickness)
                         : glm::vec3(thickness, height, spanZ),
                 kWallColor);
  }

  // Generated objects keep clear of the listed ones, the furniture and the
  // pusher's starting spot.
  std::vector<Footprint> occupied;
  if (room) {
    addRoom(scene, *room, arena, occupied);
  }
  for (const ObjectSpec &spec : scenario.objects) {
    occupied.push_back(
        footprintOf(spec.position, spec.rotationRadians, spec.size));
  }
  if (scenario.pusher) {
    const PusherSpec &pusher = *scenario.pusher;
    occupied.push_back(footprintOf(
        {pusher.position.x, 0.0F, pusher.position.y}, {0.0F, 0.0F, 0.0F},
        {pusher.width, pusher.height, pusher.thickness}));
  }
  std::vector<ObjectSpec> objects = scenario.objects;
  Random random(scenario.seed);
  for (const GenerationRule &rule : scenario.generate) {
    const std::vector<ObjectSpec> placed =
        generateObjects(rule, random, occupied);
    objects.insert(objects.end(), placed.begin(), placed.end());
    if (static_cast<int>(placed.size()) < rule.count) {
      scene.warnings.push_back("placed " + std::to_string(placed.size()) +
                               " of " + std::to_string(rule.count) + " " +
                               rule.kind + ": no room left in the area");
    }
  }
  // A random mix of everyday objects (P7.5), after the rules, from the same
  // seeded generator.
  if (scenario.randomObjects) {
    const std::vector<ObjectSpec> mix =
        drawObjectSet(*scenario.randomObjects, random, occupied);
    objects.insert(objects.end(), mix.begin(), mix.end());
  }

  for (const ObjectSpec &spec : objects) {
    Object object;
    object.shape = spec.shape;
    object.transform = {spec.position,
                        rotationFromEulerRadians(spec.rotationRadians),
                        spec.size};
    object.mass = spec.density
                      ? *spec.density * shapeVolume(spec.shape, spec.size)
                      : spec.mass;
    object.friction = spec.friction;
    object.rollingFriction = spec.rollingFriction;
    object.restitution = spec.restitution;
    object.isStatic = spec.isStatic;
    scene.world.addObject(object);
    const glm::vec3 fallback = spec.isStatic                 ? kWallColor
                               : spec.shape == Shape::Box    ? kBoxColor
                               : spec.shape == Shape::Sphere ? kBallColor
                                                             : kCylinderColor;
    // A texture carries its own colours: no tint unless one was asked for.
    scene.colors.push_back(
        spec.color.value_or(spec.texture.empty() ? fallback : glm::vec3(1.0F)));
    if (!spec.texture.empty()) {
      scene.textures.resize(scene.colors.size());
      scene.textures.back() = spec.texture;
    } else if (spec.isStatic && spec.shape == Shape::Box && scenario.room &&
               !scenario.room->wallTexture.empty()) {
      // In a room, a plain static box is an inner wall: built like the
      // room's walls, tiled the same way (P10.1).
      scene.colors.back() = spec.color.value_or(glm::vec3(1.0F));
      scene.textures.resize(scene.colors.size());
      scene.tileMetres.resize(scene.colors.size(), 0.0F);
      scene.textures.back() = scenario.room->wallTexture;
      scene.tileMetres.back() = scenario.room->tileMetres;
    }
  }

  if (scenario.pusher) {
    const PusherSpec &spec = *scenario.pusher;
    Object blade;
    blade.transform.position = {spec.position.x, spec.height / 2.0F,
                                spec.position.y};
    blade.transform.scale = {spec.width, spec.height, spec.thickness};
    const std::uint32_t id = scene.world.addObject(blade);
    if (spec.robot) {
      // The blade in steel with hazard stripes, the robot drawn behind it.
      scene.colors.push_back(glm::vec3(1.0F));
      scene.textures.resize(scene.colors.size());
      scene.textures.back() = "robot/blade.png";
      scene.drawRobot = true;
    } else {
      scene.colors.push_back(kPusherColor);
    }
    scene.world.setPusher(id, spec.maxSpeed);
  }
  return scene;
}

} // namespace rubblesim
