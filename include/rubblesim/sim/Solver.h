#pragma once

#include "rubblesim/sim/Contact.h"
#include "rubblesim/sim/Object.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace rubblesim {

struct SolverSettings {
  // Passes over all contacts per step. Each pass fixes one contact at a time,
  // which can disturb the ones already fixed; repeating lets the corrections
  // spread through stacks and piles. 8 is a common default.
  int iterations = 8;
  // Objects meeting slower than this (m/s) don't bounce, whatever their
  // restitution: otherwise resting objects would hop forever on the tiny
  // speed gravity gives them each step.
  float restitutionThreshold = 1.0F;
  // Start each contact from the impulse it needed last step (warm starting).
  bool warmStart = true;
  // Position correction: overlap up to `slop` metres is left alone, so resting
  // contacts stay in contact instead of being nudged apart and falling back
  // every tick. Beyond it, each step removes this share of the excess.
  float slop = 0.005F;
  float correctionRate = 0.4F;
  // The floor's friction coefficient. Combined with an object's own like two
  // objects' are: sqrt(a x b).
  float floorFriction = 0.5F;
  // How fast (m/s) a box whose centre hangs beyond its support is moved off
  // the edge, standing in for tipping (see Support.h). 0 turns it off.
  float tipSpeed = 0.5F;
};

// A free object resting on the floor plane, and the total upward impulse the
// floor gave it this step (newton-seconds).
struct FloorContact {
  std::uint32_t id = 0;
  float impulse = 0.0F;
  glm::vec3 frictionImpulse{0.0F, 0.0F, 0.0F}; // along the floor (y = 0)
};

// Everything the solver found and pushed in one step. Kept in the world state:
// the next step warm-starts from it, and later phases record it.
struct ContactSet {
  std::vector<Contact> contacts;   // sorted by pair
  std::vector<FloorContact> floor; // sorted by id
};

// The velocity part of collision response (sequential impulses). Changes the
// velocities of free objects so that no contact is still closing:
//
// - each contact gets a push (impulse) along its normal, shared by inverse
//   mass, so light objects move more; static and kinematic objects don't move;
// - contacts meeting faster than the threshold bounce apart at restitution x
//   their closing speed (the higher restitution of the two);
// - contacts only push, never pull: the total impulse on each stays >= 0;
// - free objects resting on the floor (bounds within 0.1 mm of it) can't move
//   down into it;
// - friction resists sliding across each contact (and along the floor), with
//   an impulse up to friction x the normal impulse (Coulomb's law): enough to
//   stop gentle sliding completely, not enough to stop a hard shove at once.
//
// `found.contacts` are the contacts to solve; the floor contacts are found
// here. Contacts that existed in `previous` (same pair, same normal) start
// from last step's impulses. Contacts are solved in the order given (sorted
// pairs) on every pass, so the result is deterministic. Each contact's
// normalImpulse ends as its total. Positions are not changed.
void solveContacts(std::span<Object> objects, ContactSet &found,
                   const ContactSet &previous, float floorHeight,
                   const SolverSettings &settings);

// Position correction: pushes apart objects that still overlap after moving,
// by moving them directly (velocities are not touched, so no energy is added).
// Each contact's pair is measured again at its current bounds; the overlap
// beyond the slop is reduced by correctionRate, shared by inverse mass like an
// impulse. Moved objects get new bounds. One pass in contact order.
void correctPositions(std::span<Object> objects,
                      std::span<const Contact> contacts,
                      const SolverSettings &settings);

} // namespace rubblesim
