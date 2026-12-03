#pragma once

#include <glm/vec2.hpp>

namespace rubblesim {

// What the controls ask for during one tick. Live keys, scripts and replays all
// produce one of these per tick (P2.5 adds the sources), so the world can't
// tell them apart.
struct InputCommand {
  // Where to drive the pusher on the floor: x and z, each from -1 to 1. The
  // pusher arrives in P2.6.
  glm::vec2 pusherMove{0.0F, 0.0F};
};

} // namespace rubblesim
