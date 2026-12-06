#include "rubblesim/app/KeyboardInput.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

namespace rubblesim {

InputCommand KeyboardInput::commandFor(std::uint64_t /*tick*/) {
  // Holding a key is a state, so polling it is fine (unlike taps, see Input).
  const auto down = [this](int key, int alternative) {
    return glfwGetKey(window, key) == GLFW_PRESS ||
           glfwGetKey(window, alternative) == GLFW_PRESS;
  };
  InputCommand command;
  command.pusherMove = moveFromKeys(
      down(GLFW_KEY_W, GLFW_KEY_UP), down(GLFW_KEY_S, GLFW_KEY_DOWN),
      down(GLFW_KEY_A, GLFW_KEY_LEFT), down(GLFW_KEY_D, GLFW_KEY_RIGHT));
  return command;
}

} // namespace rubblesim
