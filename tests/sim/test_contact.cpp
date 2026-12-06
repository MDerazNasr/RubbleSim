#include "rubblesim/sim/Contact.h"
#include "rubblesim/sim/Random.h"

#include <doctest/doctest.h>
#include <glm/geometric.hpp>

using rubblesim::Contact;
using rubblesim::makeContact;
using rubblesim::Object;

namespace {

// A box of `size` centred at `position`, with id and bounds as the world sets
// them.
Object box(std::uint32_t id, const glm::vec3 &position,
           const glm::vec3 &size = {1.0F, 1.0F, 1.0F}) {
  Object object;
  object.id = id;
  object.transform.position = position;
  object.transform.scale = size;
  object.bounds = rubblesim::aabbFromTransform(object.transform);
  return object;
}

Contact contactOf(const Object &a, const Object &b) {
  const std::optional<Contact> contact = makeContact(a, b);
  REQUIRE(contact.has_value());
  return *contact;
}

void checkClose(const glm::vec3 &actual, const glm::vec3 &expected) {
  CHECK(actual.x == doctest::Approx(expected.x));
  CHECK(actual.y == doctest::Approx(expected.y));
  CHECK(actual.z == doctest::Approx(expected.z));
}

} // namespace

TEST_CASE("Boxes side by side get a normal along x towards the second") {
  // Overlap 0.2 in x, 1 in y and z: x is the shortest way out.
  const Contact contact =
      contactOf(box(0, {0.0F, 0.5F, 0.0F}), box(1, {0.8F, 0.5F, 0.0F}));
  CHECK(contact.first == 0);
  CHECK(contact.second == 1);
  CHECK(contact.normal == glm::vec3(1.0F, 0.0F, 0.0F));
  CHECK(contact.penetration == doctest::Approx(0.2F));
  // The overlap region spans x 0.3 to 0.5, y 0 to 1, z -0.5 to 0.5.
  checkClose(contact.point, {0.4F, 0.5F, 0.0F});
}

TEST_CASE("The normal points towards the second object, whichever side") {
  const Contact contact =
      contactOf(box(0, {0.0F, 0.5F, 0.0F}), box(1, {-0.8F, 0.5F, 0.0F}));
  CHECK(contact.normal == glm::vec3(-1.0F, 0.0F, 0.0F));
}

TEST_CASE("A box sinking into the one below gets an upward normal") {
  // The top box has sunk 5 cm: y overlap 0.05, x and z overlap 0.8 and 1.
  const Contact contact =
      contactOf(box(0, {0.0F, 0.5F, 0.0F}), box(1, {0.2F, 1.45F, 0.0F}));
  CHECK(contact.normal == glm::vec3(0.0F, 1.0F, 0.0F));
  CHECK(contact.penetration == doctest::Approx(0.05F));
  checkClose(contact.point, {0.1F, 0.975F, 0.0F});
}

TEST_CASE("The smallest overlap wins, even on z") {
  // A long plank across a crate: overlaps x 1, y 0.5, z 0.1.
  const Contact contact =
      contactOf(box(0, {0.0F, 0.5F, 0.0F}),
                box(1, {0.0F, 0.5F, -0.6F}, {3.0F, 0.5F, 0.4F}));
  CHECK(contact.normal == glm::vec3(0.0F, 0.0F, -1.0F));
  CHECK(contact.penetration == doctest::Approx(0.1F));
}

TEST_CASE("A small box inside a big one is pushed out of the nearest side") {
  // The small box (x 1.25 to 1.75) is entirely inside the big one (x -2 to 2).
  // The overlap region is only 0.5 wide, but it must move 0.75 to get out.
  const Contact contact =
      contactOf(box(0, {0.0F, 0.0F, 0.0F}, {4.0F, 4.0F, 4.0F}),
                box(1, {1.5F, 0.0F, 0.0F}, {0.5F, 0.5F, 0.5F}));
  CHECK(contact.normal == glm::vec3(1.0F, 0.0F, 0.0F));
  CHECK(contact.penetration == doctest::Approx(0.75F));
  checkClose(contact.point, {1.5F, 0.0F, 0.0F});
}

TEST_CASE("Touching boxes give a contact with zero penetration") {
  // Resting exactly on top: the solver needs this contact to hold it up.
  const Contact contact =
      contactOf(box(0, {0.0F, 0.5F, 0.0F}), box(1, {0.0F, 1.5F, 0.0F}));
  CHECK(contact.normal == glm::vec3(0.0F, 1.0F, 0.0F));
  CHECK(contact.penetration == 0.0F);
  checkClose(contact.point, {0.0F, 1.0F, 0.0F});
}

TEST_CASE("Separated boxes give no contact") {
  CHECK_FALSE(
      makeContact(box(0, {0.0F, 0.5F, 0.0F}), box(1, {2.0F, 0.5F, 0.0F}))
          .has_value());
}

TEST_CASE("Swapping the objects flips the normal and keeps the rest") {
  const Object a = box(0, {0.0F, 0.5F, 0.0F});
  const Object b = box(1, {0.3F, 1.2F, 0.1F});
  const Contact ab = contactOf(a, b);
  const Contact ba = contactOf(b, a);
  CHECK(ba.normal == -ab.normal);
  CHECK(ba.penetration == ab.penetration);
  CHECK(ba.point == ab.point);
}

TEST_CASE("Equal centres and equal overlaps resolve the same way every time") {
  // Identical boxes in the same place: every axis overlaps fully and the
  // centres match. The first axis (x) and the positive direction are chosen.
  const Contact contact =
      contactOf(box(0, {1.0F, 0.5F, 1.0F}), box(1, {1.0F, 0.5F, 1.0F}));
  CHECK(contact.normal == glm::vec3(1.0F, 0.0F, 0.0F));
  CHECK(contact.penetration == doctest::Approx(1.0F));
}

TEST_CASE("Moving the second object by the penetration along the normal "
          "leaves them just touching") {
  // The defining property of the contact, checked on many random pairs.
  rubblesim::Random random(11);
  int checked = 0;
  for (int trial = 0; trial < 500; ++trial) {
    const Object a =
        box(0, {0.0F, 0.0F, 0.0F},
            {random.uniform(0.2F, 2.0F), random.uniform(0.2F, 2.0F),
             random.uniform(0.2F, 2.0F)});
    const Object b =
        box(1,
            {random.uniform(-1.5F, 1.5F), random.uniform(-1.5F, 1.5F),
             random.uniform(-1.5F, 1.5F)},
            {random.uniform(0.2F, 2.0F), random.uniform(0.2F, 2.0F),
             random.uniform(0.2F, 2.0F)});
    const std::optional<Contact> contact = makeContact(a, b);
    if (!contact) {
      continue;
    }
    ++checked;
    CAPTURE(trial);
    CHECK(glm::length(contact->normal) == 1.0F);
    CHECK(contact->penetration >= 0.0F);
    // The point is inside both boxes.
    for (int axis = 0; axis < 3; ++axis) {
      CHECK(contact->point[axis] >= a.bounds.min[axis]);
      CHECK(contact->point[axis] <= a.bounds.max[axis]);
      CHECK(contact->point[axis] >= b.bounds.min[axis]);
      CHECK(contact->point[axis] <= b.bounds.max[axis]);
    }
    // Pushed out along the normal, the boxes end up touching on that axis.
    rubblesim::Aabb moved = b.bounds;
    moved.min += contact->normal * contact->penetration;
    moved.max += contact->normal * contact->penetration;
    const int axis = contact->normal.x != 0.0F   ? 0
                     : contact->normal.y != 0.0F ? 1
                                                 : 2;
    const float gap = contact->normal[axis] > 0.0F
                          ? moved.min[axis] - a.bounds.max[axis]
                          : a.bounds.min[axis] - moved.max[axis];
    CHECK(gap == doctest::Approx(0.0F).epsilon(1e-5));
  }
  CHECK(checked > 100);
}

TEST_CASE("makeContacts keeps the pairs' order and skips stale pairs") {
  const std::vector<Object> objects{
      box(0, {0.0F, 0.5F, 0.0F}), box(1, {0.8F, 0.5F, 0.0F}),
      box(2, {0.0F, 1.4F, 0.0F}), box(3, {5.0F, 0.5F, 0.0F})};
  // (0, 3) no longer overlaps, as if the objects moved since the broadphase.
  const std::vector<rubblesim::ObjectPair> pairs{{0, 1}, {0, 2}, {0, 3}};
  const std::vector<Contact> contacts = rubblesim::makeContacts(objects, pairs);
  REQUIRE(contacts.size() == 2);
  CHECK(contacts[0].first == 0);
  CHECK(contacts[0].second == 1);
  CHECK(contacts[1].second == 2);
  CHECK(contacts[1].normal == glm::vec3(0.0F, 1.0F, 0.0F));
}
