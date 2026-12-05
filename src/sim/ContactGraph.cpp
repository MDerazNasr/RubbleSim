#include "rubblesim/sim/ContactGraph.h"

#include <algorithm>
#include <numeric>

namespace rubblesim {

namespace {

// Can this object be part of a group: loose, not scenery or the pusher.
bool joinsGroups(const Object &object) {
  return !object.isStatic && !object.isKinematic;
}

// Union-find ("disjoint sets"): each object points at a parent, and following
// parents leads to its set's root. Two objects are in the same set exactly
// when they have the same root.
class DisjointSets {
public:
  explicit DisjointSets(std::size_t count) : parent(count) {
    std::iota(parent.begin(), parent.end(), std::uint32_t{0}); // own roots
  }

  std::uint32_t root(std::uint32_t id) {
    while (parent[id] != id) {
      parent[id] = parent[parent[id]]; // path halving: shortcut as we go
      id = parent[id];
    }
    return id;
  }

  // Merges two sets: one root becomes the other's child. Which one doesn't
  // change the sets; findContactGroups numbers them by lowest id anyway.
  void join(std::uint32_t a, std::uint32_t b) {
    const std::uint32_t rootA = root(a);
    const std::uint32_t rootB = root(b);
    if (rootA != rootB) {
      parent[std::max(rootA, rootB)] = std::min(rootA, rootB);
    }
  }

private:
  std::vector<std::uint32_t> parent;
};

} // namespace

ContactGroups findContactGroups(std::span<const Object> objects,
                                std::span<const Contact> contacts) {
  const std::size_t count = objects.size();
  DisjointSets sets(count);
  std::vector<bool> touched(count, false);
  for (const Contact &contact : contacts) {
    if (contact.first >= count || contact.second >= count) {
      continue; // not one of these objects
    }
    if (joinsGroups(objects[contact.first]) &&
        joinsGroups(objects[contact.second])) {
      sets.join(contact.first, contact.second);
      touched[contact.first] = true;
      touched[contact.second] = true;
    }
  }

  ContactGroups result;
  result.groupOf.assign(count, ContactGroups::kNoGroup);
  std::vector<std::uint32_t> groupOfRoot(count, ContactGroups::kNoGroup);
  std::vector<std::size_t> sizes;
  // Ids in order: a group gets the next number when its first (lowest-id)
  // member is reached, so numbering depends only on the sets, not on which
  // object became each set's root.
  for (std::uint32_t id = 0; id < count; ++id) {
    if (!touched[id]) {
      continue;
    }
    std::uint32_t &group = groupOfRoot[sets.root(id)];
    if (group == ContactGroups::kNoGroup) {
      group = static_cast<std::uint32_t>(sizes.size());
      sizes.push_back(0);
    }
    result.groupOf[id] = group;
    ++sizes[group];
  }
  result.groupCount = sizes.size();
  if (!sizes.empty()) {
    result.largestGroup = *std::max_element(sizes.begin(), sizes.end());
  }
  return result;
}

} // namespace rubblesim
