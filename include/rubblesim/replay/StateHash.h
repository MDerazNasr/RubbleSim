#pragma once

#include "rubblesim/sim/Object.h"
#include "rubblesim/sim/WorldState.h"

#include <glm/gtc/quaternion.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <string>

namespace rubblesim {

// FNV-1a, 64-bit: a simple, well-known hash (P6.1). Start from a fixed
// "offset basis"; for each byte, XOR it into the hash, then multiply by a
// fixed prime. Every byte changes every later bit, so changing any input byte
// almost certainly changes the result.
//
// Not cryptographic (anyone could build two states with the same hash on
// purpose), but this only has to notice accidental differences, and it is
// short, fast enough and gives the same answer on every machine.
class StateHasher {
public:
  static constexpr std::uint64_t kOffsetBasis = 0xcbf29ce484222325ULL;
  static constexpr std::uint64_t kPrime = 0x00000100000001b3ULL;

  void addByte(std::uint8_t byte) {
    hash ^= byte;
    hash *= kPrime; // wraps round modulo 2^64: unsigned overflow is defined
  }

  // Whole numbers go in least significant byte first (little-endian),
  // spelled out with shifts, so the hash doesn't depend on how this computer
  // lays numbers out in memory.
  void add(std::uint32_t value);
  void add(std::uint64_t value);
  void add(bool value) { addByte(value ? 1 : 0); }
  // A float goes in as its exact bit pattern, not its value rounded to
  // anything: one unit in the last place is a difference. (So 0.0 and -0.0,
  // equal as numbers, hash differently. Determinism means identical bits.)
  void add(float value);
  void add(const glm::vec2 &value);
  void add(const glm::vec3 &value);
  void add(const glm::quat &value);

  std::uint64_t value() const { return hash; }

private:
  std::uint64_t hash = kOffsetBasis;
};

// The hash of one object's changing state: position, rotation, velocity,
// spin, sleep flag and rest timer. Its constants (shape, size, mass,
// friction...) can't change during a run, and its bounds follow from its
// transform, so they are left out.
std::uint64_t hashObject(const Object &object);

// The hash of everything in a world state that changes and decides what
// happens next: the tick, the last command, every object (in id order, as
// hashObject), the pusher's heading, and each contact's pair and impulses
// (the next step starts its solver from them). Two worlds with the same hash
// are, as far as anyone can tell, in the same state.
std::uint64_t hashState(const WorldState &state);

// A hash as 16 hexadecimal digits, for printing: "0123456789abcdef".
std::string hashText(std::uint64_t hash);

} // namespace rubblesim
