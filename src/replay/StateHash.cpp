#include "rubblesim/replay/StateHash.h"

#include <bit>
#include <cstdio>

namespace rubblesim {

void StateHasher::add(std::uint32_t value) {
  for (int shift = 0; shift < 32; shift += 8) {
    addByte(static_cast<std::uint8_t>(value >> shift));
  }
}

void StateHasher::add(std::uint64_t value) {
  for (int shift = 0; shift < 64; shift += 8) {
    addByte(static_cast<std::uint8_t>(value >> shift));
  }
}

void StateHasher::add(float value) {
  // bit_cast: the same 32 bits, read as a whole number. No conversion, so
  // nothing is rounded away.
  add(std::bit_cast<std::uint32_t>(value));
}

void StateHasher::add(const glm::vec2 &value) {
  add(value.x);
  add(value.y);
}

void StateHasher::add(const glm::vec3 &value) {
  add(value.x);
  add(value.y);
  add(value.z);
}

void StateHasher::add(const glm::quat &value) {
  add(value.w);
  add(value.x);
  add(value.y);
  add(value.z);
}

namespace {

// Field by field, never the struct's raw bytes: the result then doesn't
// depend on padding, on field order in memory, or on fields added later that
// aren't state.
void addObject(StateHasher &hasher, const Object &object) {
  hasher.add(object.id);
  hasher.add(object.transform.position);
  hasher.add(object.transform.rotation);
  hasher.add(object.velocity);
  hasher.add(object.angularVelocity);
  hasher.add(object.isSleeping);
  hasher.add(object.restSeconds);
}

} // namespace

std::uint64_t hashObject(const Object &object) {
  StateHasher hasher;
  addObject(hasher, object);
  return hasher.value();
}

std::uint64_t hashState(const WorldState &state) {
  StateHasher hasher;
  hasher.add(state.tick);
  hasher.add(state.lastCommand.pusherMove);
  // Counts first: without them, objects [A, B] then contacts [] could hash
  // the same bytes as objects [A] then something that happens to look like B.
  hasher.add(static_cast<std::uint64_t>(state.objects.size()));
  for (const Object &object : state.objects) {
    addObject(hasher, object);
  }
  hasher.add(state.pusher.has_value());
  if (state.pusher) {
    hasher.add(state.pusher->objectId);
    hasher.add(state.pusher->headingRadians);
  }
  // The contacts the next step warm-starts from: which pairs, and how hard
  // each was pushed. (Points and normals are found afresh each step.)
  hasher.add(static_cast<std::uint64_t>(state.contacts.contacts.size()));
  for (const Contact &contact : state.contacts.contacts) {
    hasher.add(contact.first);
    hasher.add(contact.second);
    hasher.add(contact.normalImpulse);
    hasher.add(contact.frictionImpulse);
  }
  hasher.add(static_cast<std::uint64_t>(state.contacts.floor.size()));
  for (const FloorContact &floor : state.contacts.floor) {
    hasher.add(floor.id);
    hasher.add(floor.impulse);
    hasher.add(floor.frictionImpulse);
  }
  return hasher.value();
}

std::string hashText(std::uint64_t hash) {
  char text[17];
  std::snprintf(text, sizeof(text), "%016llx",
                static_cast<unsigned long long>(hash));
  return text;
}

} // namespace rubblesim
