#include "rubblesim/app/Input.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>

namespace rubblesim {

namespace {

glm::vec2 readCursor(GLFWwindow *window) {
  double x = 0.0;
  double y = 0.0;
  glfwGetCursorPos(window, &x, &y);
  return {static_cast<float>(x), static_cast<float>(y)};
}

} // namespace

void Input::attach(GLFWwindow *newWindow) {
  window = newWindow;
  cursor = readCursor(window);

  // Scrolling has no "current state" to ask for, only events. GLFW is a C
  // library, so its callback is a plain function; the window's user pointer
  // leads it back to this object.
  glfwSetWindowUserPointer(window, this);
  glfwSetScrollCallback(window, [](GLFWwindow *source, double, double yOffset) {
    auto *input = static_cast<Input *>(glfwGetWindowUserPointer(source));
    input->pendingScroll += static_cast<float>(yOffset);
  });

  // A key press is also an event: polling would miss a tap shorter than a
  // frame.
  glfwSetKeyCallback(
      window, [](GLFWwindow *source, int key, int, int action, int) {
        auto *input = static_cast<Input *>(glfwGetWindowUserPointer(source));
        if (action == GLFW_PRESS) {
          input->pendingPresses.push_back(key);
        } else if (action == GLFW_REPEAT) {
          input->pendingRepeats.push_back(key);
        }
      });
}

void Input::update() {
  const glm::vec2 newCursor = readCursor(window);
  cursorDelta = newCursor - cursor;
  cursor = newCursor;

  frameScroll = pendingScroll;
  pendingScroll = 0.0F;

  framePresses.swap(pendingPresses);
  pendingPresses.clear();
  frameRepeats.swap(pendingRepeats);
  pendingRepeats.clear();
}

bool Input::wasPressed(int key) const {
  return std::find(framePresses.begin(), framePresses.end(), key) !=
         framePresses.end();
}

bool Input::wasPressedOrRepeated(int key) const {
  return wasPressed(key) || std::find(frameRepeats.begin(), frameRepeats.end(),
                                      key) != frameRepeats.end();
}

bool Input::isOrbiting() const {
  return glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS &&
         !isPanning();
}

bool Input::isPanning() const {
  const bool shift = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
                     glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;
  return glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS ||
         (shift &&
          glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS);
}

} // namespace rubblesim
