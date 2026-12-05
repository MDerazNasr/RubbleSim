#include "rubblesim/rendering/DebugOverlays.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace rubblesim {

glm::vec3 stateColor(const Object &object) {
  if (object.isStatic) {
    return debugColor::kStatic;
  }
  if (object.isKinematic) {
    return debugColor::kPusher;
  }
  return object.isSleeping ? debugColor::kAsleep : debugColor::kAwake;
}

void addBounds(DebugLines &lines, std::span<const Object> objects) {
  for (const Object &object : objects) {
    addBox(lines, object.bounds, stateColor(object));
  }
}

float normalArrowLength(float strength) {
  return std::min(1.0F, 0.05F + 0.1F * std::sqrt(std::max(strength, 0.0F)));
}

void addArrow(DebugLines &lines, const glm::vec3 &from,
              const glm::vec3 &direction, float length, const glm::vec3 &color,
              DebugLayer layer) {
  const glm::vec3 tip = from + direction * length;
  lines.line(from, tip, color, layer);
  // The head: two lines back from the tip, a quarter of the length (at most
  // 6 cm), splayed sideways. Sideways is any direction across the arrow:
  // across it and the vertical, or across it and x for a vertical arrow.
  const float head = std::min(0.25F * length, 0.06F);
  glm::vec3 side = glm::cross(direction, glm::vec3(0.0F, 1.0F, 0.0F));
  if (glm::length(side) < 0.1F) {
    side = glm::cross(direction, glm::vec3(1.0F, 0.0F, 0.0F));
  }
  side = glm::normalize(side) * (0.5F * head);
  const glm::vec3 back = tip - direction * head;
  lines.line(tip, back + side, color, layer);
  lines.line(tip, back - side, color, layer);
}

void addContacts(DebugLines &lines, std::span<const Contact> contacts) {
  constexpr float cross = 0.03F; // half the cross's size, in metres
  for (const Contact &contact : contacts) {
    const glm::vec3 &p = contact.point;
    for (int axis = 0; axis < 3; ++axis) {
      glm::vec3 offset(0.0F);
      offset[axis] = cross;
      lines.line(p - offset, p + offset, debugColor::kContact,
                 DebugLayer::OnTop);
    }
    addArrow(lines, p, contact.normal, normalArrowLength(contact.normalImpulse),
             debugColor::kNormal, DebugLayer::OnTop);
  }
}

void addVelocities(DebugLines &lines, std::span<const Object> objects) {
  for (const Object &object : objects) {
    if (object.isStatic || object.isSleeping) {
      continue;
    }
    const float speed = glm::length(object.velocity);
    if (speed < kSlowestDrawnSpeed) {
      continue;
    }
    addArrow(lines, object.transform.position, object.velocity / speed,
             speed * kVelocityArrowSeconds, debugColor::kVelocity,
             DebugLayer::OnTop);
  }
}

void addContactGraph(DebugLines &lines, std::span<const Object> objects,
                     std::span<const Contact> contacts) {
  for (const Contact &contact : contacts) {
    if (contact.first >= objects.size() || contact.second >= objects.size()) {
      continue;
    }
    for (const std::uint32_t id : {contact.first, contact.second}) {
      const Object &object = objects[id];
      if (!object.isStatic) {
        lines.line(object.transform.position, contact.point, debugColor::kPair,
                   DebugLayer::OnTop);
      }
    }
  }
}

void addGridCells(DebugLines &lines, std::span<const SpatialHash::Cell> cells,
                  float cellSize) {
  if (!(cellSize > 0.0F)) {
    return;
  }
  for (const SpatialHash::Cell &cell : cells) {
    addBox(lines, SpatialHash::cellBounds(cell.coord, cellSize),
           cell.objects >= 2 ? debugColor::kCellShared
                             : debugColor::kCellAlone);
  }
}

} // namespace rubblesim
