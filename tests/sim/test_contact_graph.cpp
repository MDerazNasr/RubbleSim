// P5.6: touching groups (islands) from the contact graph.
#include "rubblesim/sim/ContactGraph.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

using rubblesim::Contact;
using rubblesim::ContactGroups;
using rubblesim::Object;

namespace {

std::vector<Object> looseObjects(std::uint32_t count) {
  std::vector<Object> objects(count);
  for (std::uint32_t id = 0; id < count; ++id) {
    objects[id].id = id;
  }
  return objects;
}

Contact touching(std::uint32_t a, std::uint32_t b) {
  Contact contact;
  contact.first = a;
  contact.second = b;
  return contact;
}

constexpr std::uint32_t kNone = ContactGroups::kNoGroup;

} // namespace

TEST_CASE("Chains of contacts make groups; untouched objects are in none") {
  // 0-1-2 a chain, 3-4 a pair, 5 alone.
  const auto objects = looseObjects(6);
  const std::vector<Contact> contacts{touching(1, 2), touching(3, 4),
                                      touching(0, 1)};
  const ContactGroups groups = rubblesim::findContactGroups(objects, contacts);
  CHECK(groups.groupCount == 2);
  CHECK(groups.largestGroup == 3);
  CHECK(groups.groupOf == std::vector<std::uint32_t>{0, 0, 0, 1, 1, kNone});
}

TEST_CASE("Scenery and the pusher don't join groups") {
  auto objects = looseObjects(5);
  objects[0].isStatic = true;    // the floor
  objects[4].isKinematic = true; // the blade
  // Crates 1 and 2 both rest on the floor; 2 and 3 both touch the blade.
  const std::vector<Contact> contacts{touching(0, 1), touching(0, 2),
                                      touching(2, 4), touching(3, 4)};
  const ContactGroups groups = rubblesim::findContactGroups(objects, contacts);
  CHECK(groups.groupCount == 0);
  CHECK(groups.largestGroup == 0);
  CHECK(std::all_of(groups.groupOf.begin(), groups.groupOf.end(),
                    [](std::uint32_t g) { return g == kNone; }));
}

TEST_CASE("Groups don't depend on the order of the contacts") {
  // A ring and a branch: 1-2, 2-3, 3-1, 3-5; then 4-6 separately.
  const auto objects = looseObjects(7);
  std::vector<Contact> contacts{touching(1, 2), touching(2, 3), touching(1, 3),
                                touching(3, 5), touching(4, 6)};
  const ContactGroups first = rubblesim::findContactGroups(objects, contacts);
  std::reverse(contacts.begin(), contacts.end());
  const ContactGroups second = rubblesim::findContactGroups(objects, contacts);
  CHECK(first.groupOf == second.groupOf);
  // Numbered by lowest id: the group with object 1 first, then object 4's.
  CHECK(first.groupOf == std::vector<std::uint32_t>{kNone, 0, 0, 0, 1, 0, 1});
  CHECK(first.largestGroup == 4);
}

TEST_CASE("A long chain is one group") {
  // Joined from the far end first, the worst order for a naive union-find.
  const auto objects = looseObjects(1000);
  std::vector<Contact> contacts;
  for (std::uint32_t id = 999; id > 0; --id) {
    contacts.push_back(touching(id - 1, id));
  }
  const ContactGroups groups = rubblesim::findContactGroups(objects, contacts);
  CHECK(groups.groupCount == 1);
  CHECK(groups.largestGroup == 1000);
  CHECK(groups.groupOf[999] == 0);
}

TEST_CASE("Contacts naming unknown objects are ignored") {
  const auto objects = looseObjects(2);
  const std::vector<Contact> contacts{touching(0, 7)};
  const ContactGroups groups = rubblesim::findContactGroups(objects, contacts);
  CHECK(groups.groupCount == 0);
  CHECK(groups.groupOf == std::vector<std::uint32_t>{kNone, kNone});
}
