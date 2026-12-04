#include "rubblesim/sim/Contact.h"

#include <glm/common.hpp>

namespace rubblesim {

std::optional<Contact> makeContact(const Object &first, const Object &second) {
  const Aabb &a = first.bounds;
  const Aabb &b = second.bounds;
  if (!overlaps(a, b)) {
    return std::nullopt;
  }

  // How far `second` would have to move to clear `first`, along each axis in
  // each direction: up the axis until its min passes first's max, or down
  // until its max passes first's min. Both are >= 0 while they overlap.
  const glm::vec3 pushUp = a.max - b.min;
  const glm::vec3 pushDown = b.max - a.min;
  // The shorter way out on each axis. (Not simply the width of the overlap
  // region: if one box spans the other on an axis, the region is the smaller
  // box's whole width, but getting out takes longer.)
  const glm::vec3 depth = glm::min(pushUp, pushDown);

  // Separate along the axis that needs the least movement. Strict < keeps the
  // first of equal axes (x, then y, then z), so ties always resolve the same
  // way.
  int axis = 0;
  for (int candidate = 1; candidate < 3; ++candidate) {
    if (depth[candidate] < depth[axis]) {
      axis = candidate;
    }
  }

  // Up the axis if that's the shorter way (the second's centre is further up
  // than the first's). A tie (equal centres) chooses up.
  Contact contact;
  contact.first = first.id;
  contact.second = second.id;
  contact.normal = glm::vec3(0.0F);
  contact.normal[axis] = pushUp[axis] <= pushDown[axis] ? 1.0F : -1.0F;
  contact.penetration = depth[axis];
  // The point is the centre of the overlap region: the box from the higher of
  // the two minimums to the lower of the two maximums on each axis.
  const glm::vec3 low = glm::max(a.min, b.min);
  const glm::vec3 high = glm::min(a.max, b.max);
  contact.point = (low + high) * 0.5F;
  return contact;
}

std::vector<Contact> makeContacts(std::span<const Object> objects,
                                  std::span<const ObjectPair> pairs) {
  std::vector<Contact> contacts;
  contacts.reserve(pairs.size());
  for (const ObjectPair &pair : pairs) {
    if (std::optional<Contact> contact =
            makeContact(objects[pair.first], objects[pair.second])) {
      contacts.push_back(*contact);
    }
  }
  return contacts;
}

} // namespace rubblesim
