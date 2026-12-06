#pragma once

#include <glm/vec2.hpp>

namespace rubblesim {

// What the controls ask for during one tick. Live keys, scripts and replays all
// produce one of these per tick (see InputSource.h), so the world can't tell
// them apart.
struct InputCommand {
  // Where to drive the pusher on the floor: x and z, each from -1 to 1, at most
  // length 1. The pusher arrives in P2.6.
  glm::vec2 pusherMove{0.0F, 0.0F};

  // Two commands are equal when every field is (C++20 defaulted comparison).
  bool operator==(const InputCommand &) const = default;
};

// The move for four direction keys: +x right, +z towards the viewer at the
// start. Opposite keys cancel, and diagonals are scaled to length 1 so they
// aren't faster.
glm::vec2 moveFromKeys(bool forward, bool back, bool left, bool right);

} // namespace rubblesim
