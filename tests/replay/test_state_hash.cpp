#include "rubblesim/replay/StateHash.h"
#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

#include <cmath>
#include <limits>
#include <string>

using rubblesim::hashObject;
using rubblesim::hashState;
using rubblesim::Object;
using rubblesim::StateHasher;
using rubblesim::World;
using rubblesim::WorldState;

namespace {

std::uint64_t hashOfText(const std::string &text) {
  StateHasher hasher;
  for (const char c : text) {
    hasher.addByte(static_cast<std::uint8_t>(c));
  }
  return hasher.value();
}

// The next float above `value`: the smallest possible change.
float oneStepUp(float value) {
  return std::nextafter(value, std::numeric_limits<float>::infinity());
}

// A small state with something in every hashed part: two crates, one on the
// other, a pusher, and a step taken so there are contacts.
WorldState sampleState() {
  World world;
  Object crate;
  crate.transform.position = {0.5F, 0.2F, 0.5F};
  crate.transform.scale = glm::vec3(0.4F);
  world.addObject(crate);
  crate.transform.position.y = 0.59F;
  world.addObject(crate);
  Object blade;
  blade.transform.position = {2.0F, 0.25F, 0.5F};
  blade.transform.scale = {0.2F, 0.5F, 1.0F};
  world.addObject(blade);
  world.setPusher(2, 2.0F);
  world.step({{-1.0F, 0.0F}});
  return world.state();
}

// The upper crate: an object that moves and has contacts.
Object &topCrate(WorldState &state) { return state.objects[1]; }

} // namespace

TEST_CASE("The hasher is FNV-1a: it matches the published test values") {
  CHECK(StateHasher().value() == 0xcbf29ce484222325ULL); // nothing added
  CHECK(hashOfText("a") == 0xaf63dc4c8601ec8cULL);
  CHECK(hashOfText("foobar") == 0x85944171f73967e8ULL);
}

TEST_CASE("Numbers go in least significant byte first") {
  StateHasher number;
  number.add(std::uint32_t{0x04030201});
  StateHasher bytes;
  for (std::uint8_t b : {1, 2, 3, 4}) {
    bytes.addByte(b);
  }
  CHECK(number.value() == bytes.value());

  StateHasher wide;
  wide.add(std::uint64_t{0x0807060504030201ULL});
  for (std::uint8_t b : {5, 6, 7, 8}) {
    bytes.addByte(b);
  }
  CHECK(wide.value() == bytes.value());
}

TEST_CASE("A float goes in as its exact bits") {
  StateHasher one;
  one.add(1.0F);
  StateHasher bits;
  bits.add(std::uint32_t{0x3f800000}); // 1.0 in IEEE 754 single precision
  CHECK(one.value() == bits.value());

  // The smallest possible change is a different hash.
  StateHasher nudged;
  nudged.add(oneStepUp(1.0F));
  CHECK(nudged.value() != one.value());

  // Equal as numbers, different bits: different hashes.
  StateHasher zero;
  zero.add(0.0F);
  StateHasher negativeZero;
  negativeZero.add(-0.0F);
  CHECK(zero.value() != negativeZero.value());

  // Values that a cast to a whole number would merge stay apart.
  StateHasher quarter;
  quarter.add(0.25F);
  StateHasher half;
  half.add(0.5F);
  CHECK(quarter.value() != half.value());
}

TEST_CASE("The same state hashes the same; a copy too") {
  const WorldState state = sampleState();
  REQUIRE(state.contacts.contacts.size() >= 1);
  REQUIRE(!state.contacts.floor.empty());
  const WorldState copy = state;
  CHECK(hashState(state) == hashState(state));
  CHECK(hashState(copy) == hashState(state));
  CHECK(hashState(sampleState()) == hashState(state)); // built again
}

TEST_CASE("Any change to the changing state changes the hash") {
  const WorldState original = sampleState();
  const std::uint64_t before = hashState(original);

  auto changed = [&](auto change) {
    WorldState state = original;
    change(state);
    return hashState(state) != before;
  };
  CHECK(changed([](WorldState &s) { ++s.tick; }));
  CHECK(changed([](WorldState &s) { s.lastCommand.pusherMove.x = 0.5F; }));
  CHECK(changed([](WorldState &s) {
    topCrate(s).transform.position.x =
        oneStepUp(topCrate(s).transform.position.x);
  }));
  CHECK(changed([](WorldState &s) {
    topCrate(s).transform.rotation.w =
        oneStepUp(topCrate(s).transform.rotation.w);
  }));
  CHECK(changed([](WorldState &s) {
    topCrate(s).velocity.y = oneStepUp(topCrate(s).velocity.y);
  }));
  CHECK(changed([](WorldState &s) { topCrate(s).angularVelocity.z = 1e-6F; }));
  CHECK(changed([&](WorldState &s) {
    topCrate(s).isSleeping = !topCrate(s).isSleeping;
  }));
  CHECK(changed([](WorldState &s) { topCrate(s).restSeconds += 0.1F; }));
  CHECK(changed([](WorldState &s) { s.pusher->headingRadians = 0.1F; }));
  CHECK(changed([](WorldState &s) { s.pusher.reset(); }));
  CHECK(changed([](WorldState &s) {
    s.contacts.contacts[0].normalImpulse =
        oneStepUp(s.contacts.contacts[0].normalImpulse);
  }));
  CHECK(changed(
      [](WorldState &s) { s.contacts.contacts[0].frictionImpulse.x = 1e-6F; }));
  CHECK(changed([](WorldState &s) { ++s.contacts.contacts[0].second; }));
  CHECK(changed([](WorldState &s) { s.contacts.contacts.clear(); }));
  CHECK(changed([](WorldState &s) { s.contacts.floor[0].impulse += 0.1F; }));
  CHECK(changed([](WorldState &s) { s.objects.pop_back(); }));
}

TEST_CASE("Constants and derived values are left out") {
  const WorldState original = sampleState();
  WorldState state = original;
  // A crate's mass can't change during a run, and its bounds follow from its
  // position: neither is state of its own.
  state.objects[0].mass = 7.0F;
  state.objects[0].friction = 0.9F;
  state.objects[0].bounds.max.x += 1.0F;
  // Where and which way the contact was found is recomputed every step.
  state.contacts.contacts[0].point.x += 1.0F;
  state.contacts.contacts[0].penetration = 0.3F;
  CHECK(hashState(state) == hashState(original));
}

TEST_CASE("Order matters: swapping two objects' places changes the hash") {
  WorldState state = sampleState();
  const std::uint64_t before = hashState(state);
  std::swap(state.objects[0].transform.position,
            state.objects[1].transform.position);
  CHECK(hashState(state) != before);
}

TEST_CASE("An object's own hash covers its changing state only") {
  Object a;
  a.transform.position = {1.0F, 2.0F, 3.0F};
  Object b = a;
  CHECK(hashObject(a) == hashObject(b));
  b.mass = 5.0F;
  CHECK(hashObject(a) == hashObject(b));
  b.velocity.x = 0.001F;
  CHECK(hashObject(a) != hashObject(b));
  b = a;
  b.id = 1; // a different object in the same place
  CHECK(hashObject(a) != hashObject(b));
}

TEST_CASE("Two worlds run the same way hash the same every tick") {
  World first;
  World second;
  for (World *world : {&first, &second}) {
    Object crate;
    crate.transform.position = {0.0F, 2.0F, 0.0F};
    crate.transform.scale = glm::vec3(0.5F);
    world->addObject(crate);
    crate.transform.position = {0.1F, 0.25F, 0.0F};
    world->addObject(crate);
  }
  for (int tick = 0; tick < 240; ++tick) {
    first.step({});
    second.step({});
    REQUIRE(hashState(first.state()) == hashState(second.state()));
  }

  // One different command and the hashes part from that tick on.
  first.step({{0.5F, 0.0F}});
  second.step({});
  CHECK(hashState(first.state()) != hashState(second.state()));
}

TEST_CASE("A hash prints as 16 hex digits") {
  CHECK(rubblesim::hashText(0) == "0000000000000000");
  CHECK(rubblesim::hashText(0x0123456789abcdefULL) == "0123456789abcdef");
}

TEST_CASE(
    "The hash of a known state is fixed (the file format depends on it)") {
  // The expected value was worked out independently, by a 30-line Python
  // version of the same hash (docs/study/demos/P6.1-hash-reference.py).
  // Replay files (P6.5) store hashes. If this value changes, the hash's
  // definition changed and older files no longer verify: change it only on
  // purpose.
  // Built by hand, not by stepping: an optimised build may round the physics
  // differently (P4.8 lesson), and this pins only the hash.
  WorldState state;
  state.tick = 42;
  state.lastCommand.pusherMove = {0.5F, -0.25F};
  Object crate;
  crate.transform.position = {1.0F, 0.5F, -2.0F};
  crate.velocity = {0.0F, -1.5F, 0.25F};
  crate.restSeconds = 0.125F;
  state.objects.push_back(crate);
  crate.id = 1;
  crate.isSleeping = true;
  crate.transform.rotation = {0.0F, 0.0F, 1.0F, 0.0F}; // half a turn about y
  state.objects.push_back(crate);
  state.pusher = rubblesim::Pusher{1, 2.0F, 0.75F};
  rubblesim::Contact contact;
  contact.first = 0;
  contact.second = 1;
  contact.normalImpulse = 3.5F;
  contact.frictionImpulse = {0.5F, 0.0F, -0.5F};
  state.contacts.contacts.push_back(contact);
  state.contacts.floor.push_back({0, 9.75F, {0.0F, 0.0F, 0.125F}});
  CHECK(rubblesim::hashText(hashState(state)) == "08395efd163f3da5");
}
