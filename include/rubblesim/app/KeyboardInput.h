#pragma once

#include "rubblesim/sim/InputSource.h"

struct GLFWwindow;

namespace rubblesim {

// Live commands from the keyboard: W A S D or the arrow keys drive the pusher.
class KeyboardInput final : public InputSource {
public:
  explicit KeyboardInput(GLFWwindow *window) : window(window) {}

  // Reads the keys as they are now; every tick of a frame gets the same
  // command.
  InputCommand commandFor(std::uint64_t tick) override;

private:
  GLFWwindow *window;
};

} // namespace rubblesim
