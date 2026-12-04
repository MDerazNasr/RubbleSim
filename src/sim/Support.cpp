#include "rubblesim/sim/Support.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

#include <cmath>
#include <optional>
#include <vector>

namespace rubblesim {

namespace {

// Close enough to the floor to stand on it.
constexpr float kOnFloor = 0.01F;

// A rectangle on the floor plane (x, z).
struct Area {
  glm::vec2 min;
  glm::vec2 max;
};

glm::vec2 flat(const glm::vec3 &point) { return {point.x, point.z}; }

// Where two objects' footprints overlap: the area one rests on the other.
Area overlapArea(const Object &a, const Object &b) {
  return {glm::max(flat(a.bounds.min), flat(b.bounds.min)),
          glm::min(flat(a.bounds.max), flat(b.bounds.max))};
}

// Grows `area` to include `more`. Resting on two crates side by side, the
// object is held up across the gap too: what counts is the outline around all
// its supports, and for boxes that is close to this rectangle.
void include(std::optional<Area> &area, const Area &more) {
  if (!area) {
    area = more;
    return;
  }
  area->min = glm::min(area->min, more.min);
  area->max = glm::max(area->max, more.max);
}

// Removes the part of `direction` that would push `object` into something
// beside it: a box tipping against a neighbour leans on it rather than going
// through it.
glm::vec2 unblocked(glm::vec2 direction, const Object &object,
                    std::span<const Contact> contacts) {
  for (const Contact &contact : contacts) {
    if (contact.first != object.id && contact.second != object.id) {
      continue;
    }
    // Only neighbours at the side; the normal is along x or z then.
    if (std::abs(contact.normal.y) > 0.5F) {
      continue;
    }
    const glm::vec3 towards =
        contact.first == object.id ? contact.normal : -contact.normal;
    const glm::vec2 side = flat(towards);
    const float along = glm::dot(direction, side);
    if (along > 0.0F) {
      direction -= side * along;
    }
  }
  return direction;
}

bool canBeNudged(const Object &object) {
  return !object.isStatic && !object.isKinematic && !object.isSleeping;
}

} // namespace

std::size_t nudgeUnsupported(std::span<Object> objects,
                             std::span<const Contact> contacts,
                             float floorHeight, float speed, float timestep) {
  if (speed <= 0.0F) {
    return 0;
  }
  // The supported area of each object, from the contacts with things under it.
  std::vector<std::optional<Area>> support(objects.size());
  for (const Contact &contact : contacts) {
    // The normal points from first to second: up means first is underneath.
    if (contact.normal.y > 0.5F) {
      include(support[contact.second],
              overlapArea(objects[contact.first], objects[contact.second]));
    } else if (contact.normal.y < -0.5F) {
      include(support[contact.first],
              overlapArea(objects[contact.first], objects[contact.second]));
    }
  }

  std::size_t moved = 0;
  for (Object &object : objects) {
    if (!canBeNudged(object) || !support[object.id] ||
        object.bounds.min.y <= floorHeight + kOnFloor) {
      continue;
    }
    const Area &area = *support[object.id];
    const glm::vec2 centre = flat(object.transform.position);
    // The nearest supported point; if it is the centre itself, it's held up.
    const glm::vec2 away = centre - glm::clamp(centre, area.min, area.max);
    const float distance = glm::length(away);
    if (distance == 0.0F) {
      continue;
    }
    const glm::vec2 direction = unblocked(away / distance, object, contacts);
    if (glm::length(direction) < 1e-4F) {
      continue; // leaning on a neighbour
    }
    const glm::vec2 step = direction * (speed * timestep);
    object.transform.position.x += step.x;
    object.transform.position.z += step.y;
    object.bounds = aabbFromTransform(object.transform);
    // Still falling off, not resting: it mustn't fall asleep on the edge.
    object.restSeconds = 0.0F;
    ++moved;
  }
  return moved;
}

} // namespace rubblesim
