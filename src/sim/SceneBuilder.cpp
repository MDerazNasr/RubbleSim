#include "rubblesim/sim/SceneBuilder.h"

#include "rubblesim/sim/Generator.h"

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

} // namespace

Scene buildScene(const Scenario &scenario) {
  PhysicsSettings physics;
  physics.engine = scenario.engine;
  physics.gravity = scenario.gravity;
  physics.linearDamping = scenario.linearDamping;
  physics.cellSize = scenario.cellSize;
  Scene scene{
      World(1.0F / static_cast<float>(scenario.stepsPerSecond), physics),
      {},
      {},
      {}};
  const ArenaSpec &arena = scenario.arena;
  const float halfWidth = arena.width / 2.0F;
  const float halfDepth = arena.depth / 2.0F;
  const float thickness = arena.wallThickness;
  const float wallY = arena.wallHeight / 2.0F;
  // Walls stand 1 cm outside the area so the floor grid's edge lines don't
  // flicker against them; the floor reaches under them. Its top is 1 cm below
  // the grid at y = 0.
  const float wallX = halfWidth + 0.01F + thickness / 2.0F;
  const float wallZ = halfDepth + 0.01F + thickness / 2.0F;

  addStaticBox(
      scene, {0.0F, -0.06F, 0.0F},
      {arena.width + 2.0F * thickness, 0.1F, arena.depth + 2.0F * thickness},
      kFloorColor);
  const glm::vec3 alongX{arena.width + 2.0F * thickness + 0.02F,
                         arena.wallHeight, thickness};
  const glm::vec3 alongZ{thickness, arena.wallHeight, arena.depth + 0.02F};
  addStaticBox(scene, {0.0F, wallY, -wallZ}, alongX, kWallColor);
  addStaticBox(scene, {0.0F, wallY, wallZ}, alongX, kWallColor);
  addStaticBox(scene, {-wallX, wallY, 0.0F}, alongZ, kWallColor);
  addStaticBox(scene, {wallX, wallY, 0.0F}, alongZ, kWallColor);

  // Generated objects keep clear of the listed ones and of the pusher's
  // starting spot.
  std::vector<Footprint> occupied;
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
    }
  }

  if (scenario.pusher) {
    const PusherSpec &spec = *scenario.pusher;
    Object blade;
    blade.transform.position = {spec.position.x, spec.height / 2.0F,
                                spec.position.y};
    blade.transform.scale = {spec.width, spec.height, spec.thickness};
    const std::uint32_t id = scene.world.addObject(blade);
    scene.colors.push_back(kPusherColor);
    scene.world.setPusher(id, spec.maxSpeed);
  }
  return scene;
}

} // namespace rubblesim
