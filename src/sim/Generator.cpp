#include "rubblesim/sim/Generator.h"

#include "rubblesim/sim/Transform.h"

#include <glm/common.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>

#include <cmath>

namespace rubblesim {

namespace {

constexpr int kTriesPerObject = 50;
constexpr float kGap = 0.03F; // 3 cm between generated objects

// Densities in kg per cubic metre: mass = density x volume.
constexpr float kWoodDensity = 600.0F;
constexpr float kCrateDensity = 250.0F; // a hollow wooden crate
constexpr float kPipeDensity = 1500.0F; // a hollow pipe, averaged
constexpr float kConcreteDensity = 2400.0F;

// A colour near `base`, varied a little so a pile isn't one flat colour.
glm::vec3 shade(const glm::vec3 &base, Random &random) {
  const float factor = random.uniform(0.85F, 1.15F);
  return glm::min(base * factor, glm::vec3(1.0F));
}

} // namespace

Footprint footprintOf(const glm::vec3 &position,
                      const glm::vec3 &rotationRadians, const glm::vec3 &size) {
  // Each corner of the box is centre + R * (±half size). Its furthest reach
  // along world x is |R row x| . half size, and the same for z.
  const glm::mat3 rotation(
      modelMatrix({{0.0F, 0.0F, 0.0F},
                   rotationFromEulerRadians(rotationRadians),
                   {1.0F, 1.0F, 1.0F}}));
  const glm::vec3 half = size / 2.0F;
  float reachX = 0.0F;
  float reachZ = 0.0F;
  for (int axis = 0; axis < 3; ++axis) {
    // Column `axis` is where the object's own axis points in the world.
    reachX += std::abs(rotation[axis].x) * half[axis];
    reachZ += std::abs(rotation[axis].z) * half[axis];
  }
  return {{position.x - reachX, position.z - reachZ},
          {position.x + reachX, position.z + reachZ}};
}

bool overlaps(const Footprint &a, const Footprint &b, float gap) {
  return a.min.x < b.max.x + gap && b.min.x < a.max.x + gap &&
         a.min.y < b.max.y + gap && b.min.y < a.max.y + gap;
}

ObjectSpec randomObject(const std::string &kind, Random &random) {
  ObjectSpec object;
  float density = kWoodDensity;
  glm::vec3 color{0.6F, 0.6F, 0.6F};
  if (kind == "crate") {
    const float side = random.uniform(0.4F, 0.7F);
    object.size = {side, side, side};
    density = kCrateDensity;
    color = {0.85F, 0.45F, 0.20F};
  } else if (kind == "box") {
    object.size = {random.uniform(0.2F, 0.5F), random.uniform(0.2F, 0.5F),
                   random.uniform(0.2F, 0.5F)};
    density = kCrateDensity;
    color = {0.78F, 0.55F, 0.30F};
  } else if (kind == "plank") {
    object.size = {random.uniform(0.8F, 1.6F), random.uniform(0.05F, 0.12F),
                   random.uniform(0.2F, 0.35F)};
    color = {0.62F, 0.45F, 0.28F};
  } else if (kind == "pipe") {
    // Lying down: a cylinder stands along y, so turn it a quarter about x.
    const float diameter = random.uniform(0.15F, 0.3F);
    const float length = random.uniform(0.8F, 1.6F);
    object.shape = Shape::Cylinder;
    object.size = {diameter, length, diameter};
    object.rotationRadians.x = glm::half_pi<float>();
    density = kPipeDensity;
    color = {0.55F, 0.60F, 0.62F};
  } else if (kind == "barrier") {
    object.size = {random.uniform(1.0F, 2.0F), 0.8F, 0.4F};
    density = kConcreteDensity;
    color = {0.62F, 0.62F, 0.58F};
  } else { // rubble: small broken concrete
    object.size = {random.uniform(0.1F, 0.35F), random.uniform(0.08F, 0.25F),
                   random.uniform(0.1F, 0.35F)};
    density = kConcreteDensity;
    color = {0.55F, 0.53F, 0.50F};
  }
  object.rotationRadians.y = random.uniform(0.0F, glm::two_pi<float>());
  object.color = shade(color, random);

  float volume = object.size.x * object.size.y * object.size.z;
  if (object.shape == Shape::Cylinder) {
    volume *= glm::pi<float>() / 4.0F; // a cylinder fills π/4 of its box
  }
  object.mass = density * volume;

  // Resting on the floor: the centre is half the object's height up. A pipe
  // lies on its side, so its height is its diameter.
  object.position.y = object.shape == Shape::Cylinder ? object.size.x / 2.0F
                                                      : object.size.y / 2.0F;
  return object;
}

std::vector<ObjectSpec> generateObjects(const GenerationRule &rule,
                                        Random &random,
                                        std::vector<Footprint> &occupied) {
  std::vector<ObjectSpec> placed;
  for (int i = 0; i < rule.count; ++i) {
    ObjectSpec object = randomObject(rule.kind, random);
    if (!rule.texture.empty()) {
      // Mostly the picture's own colours, a third of the piece's shade, so
      // no two pieces look quite the same (P10.1).
      object.texture = rule.texture;
      object.color = glm::mix(glm::vec3(1.0F), *object.color, 0.35F);
    }
    for (int attempt = 0; attempt < kTriesPerObject; ++attempt) {
      object.position.x = random.uniform(rule.areaMin.x, rule.areaMax.x);
      object.position.z = random.uniform(rule.areaMin.y, rule.areaMax.y);
      const Footprint footprint =
          footprintOf(object.position, object.rotationRadians, object.size);

      const bool inside = footprint.min.x >= rule.areaMin.x &&
                          footprint.max.x <= rule.areaMax.x &&
                          footprint.min.y >= rule.areaMin.y &&
                          footprint.max.y <= rule.areaMax.y;
      bool clear = inside;
      for (const Footprint &other : occupied) {
        clear = clear && !overlaps(footprint, other, kGap);
      }
      if (clear) {
        occupied.push_back(footprint);
        placed.push_back(object);
        break;
      }
    }
  }
  return placed;
}

std::vector<ObjectSpec> drawObjectSet(const RandomObjectsRule &rule,
                                      Random &random,
                                      std::vector<Footprint> &occupied) {
  const int count =
      rule.minCount + random.below(rule.maxCount - rule.minCount + 1);
  std::vector<int> used(rule.kinds.size(), 0); // how many of each so far
  std::vector<ObjectSpec> placed;
  for (int i = 0; i < count; ++i) {
    // The kinds not yet used up; one of them, uniformly.
    std::vector<std::size_t> open;
    for (std::size_t k = 0; k < rule.kinds.size(); ++k) {
      if (used[k] < rule.maxPerKind) {
        open.push_back(k);
      }
    }
    if (open.empty()) {
      break;
    }
    const std::size_t which = open[static_cast<std::size_t>(
        random.below(static_cast<int>(open.size())))];
    const ObjectKind &kind = rule.kinds[which];
    ObjectSpec object = objectOfKind(kind);
    if (!kind.colours.empty()) {
      object.color = kind.colours[static_cast<std::size_t>(
          random.below(static_cast<int>(kind.colours.size())))];
    }
    // Upright, turned about the vertical; a ball turned every way, so its
    // pattern faces somewhere different each time.
    object.rotationRadians.y = random.uniform(0.0F, glm::two_pi<float>());
    if (kind.shape == Shape::Sphere) {
      object.rotationRadians.x = random.uniform(0.0F, glm::two_pi<float>());
    }
    for (int attempt = 0; attempt < kTriesPerObject; ++attempt) {
      object.position.x = random.uniform(rule.areaMin.x, rule.areaMax.x);
      object.position.z = random.uniform(rule.areaMin.y, rule.areaMax.y);
      const Footprint footprint =
          footprintOf(object.position, object.rotationRadians, object.size);
      bool clear = footprint.min.x >= rule.areaMin.x &&
                   footprint.max.x <= rule.areaMax.x &&
                   footprint.min.y >= rule.areaMin.y &&
                   footprint.max.y <= rule.areaMax.y;
      for (const Footprint &other : occupied) {
        clear = clear && !overlaps(footprint, other, kGap);
      }
      if (clear) {
        occupied.push_back(footprint);
        placed.push_back(object);
        ++used[which];
        break;
      }
    }
  }
  return placed;
}

} // namespace rubblesim
