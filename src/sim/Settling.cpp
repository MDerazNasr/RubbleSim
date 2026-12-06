#include "rubblesim/sim/Settling.h"

#include <glm/geometric.hpp>

#include <cstdio>

namespace rubblesim {

namespace {

bool isFree(const Object &object) {
  return !object.isStatic && !object.isKinematic;
}

} // namespace

bool isMoving(const Object &object) {
  return isFree(object) &&
         (glm::length(object.velocity) > SettleTimer::kSpeedLimit ||
          glm::length(object.angularVelocity) > SettleTimer::kTurnLimit);
}

void SettleTimer::record(std::span<const Object> objects, double timeSeconds) {
  if (!started) {
    started = true;
    for (const Object &object : objects) {
      if (isFree(object)) {
        start.push_back({object.id, object.transform.position});
      }
    }
  }
  now = timeSeconds;
  for (const Object &object : objects) {
    if (isMoving(object)) {
      if (!firstMotion) {
        firstMotion = timeSeconds;
      }
      lastMotion = timeSeconds;
      break;
    }
  }
  moved = 0;
  for (const Start &s : start) {
    if (s.id < objects.size() && glm::distance(objects[s.id].transform.position,
                                               s.position) > kMovedDistance) {
      ++moved;
    }
  }
}

bool SettleTimer::settled() const {
  return lastMotion && now - *lastMotion >= kHoldSeconds;
}

double SettleTimer::settlingSeconds() const {
  return firstMotion ? *lastMotion - *firstMotion : 0.0;
}

std::string SettleTimer::describe() const {
  char line[160];
  if (!firstMotion) {
    std::snprintf(line, sizeof(line), "nothing has moved yet (%.2f s)", now);
  } else if (settled()) {
    std::snprintf(line, sizeof(line),
                  "moved at %.2f s, settled %.2f s later (at %.2f s); %zu of "
                  "%zu objects moved",
                  *firstMotion, settlingSeconds(), *lastMotion, moved,
                  start.size());
  } else {
    std::snprintf(line, sizeof(line),
                  "moved at %.2f s, still moving at %.2f s; %zu of %zu "
                  "objects moved so far",
                  *firstMotion, now, moved, start.size());
  }
  return std::string("settling   ") + line;
}

} // namespace rubblesim
