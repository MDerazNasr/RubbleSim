#include "rubblesim/sim/Broadphase.h"

namespace rubblesim {

namespace {

// Moved by contacts: not static, not kinematic. Sleeping objects count, since
// a hit should wake them (P3.9).
bool isDynamic(const Object &object) {
  return !object.isStatic && !object.isKinematic;
}

} // namespace

bool canInteract(const Object &a, const Object &b) {
  return isDynamic(a) || isDynamic(b);
}

std::vector<ObjectPair> bruteForcePairs(std::span<const Object> objects) {
  std::vector<ObjectPair> pairs;
  // i < j visits each unordered pair once, never an object with itself, and in
  // sorted order: (0,1), (0,2), ..., (1,2), ...
  for (std::size_t i = 0; i < objects.size(); ++i) {
    for (std::size_t j = i + 1; j < objects.size(); ++j) {
      const Object &a = objects[i];
      const Object &b = objects[j];
      if (canInteract(a, b) && overlaps(a.bounds, b.bounds)) {
        pairs.push_back({a.id, b.id});
      }
    }
  }
  return pairs;
}

} // namespace rubblesim
