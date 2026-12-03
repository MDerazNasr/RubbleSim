#pragma once

#include <glm/vec2.hpp>

struct GLFWwindow;

namespace rubblesim {

// Mouse state for one window. Call update() once per frame, after
// glfwPollEvents(); the rest describe what happened since the last update.
class Input {
public:
  // Starts listening to the window. The Input must outlive the window and must
  // not move, because GLFW keeps a pointer to it.
  void attach(GLFWwindow *newWindow);

  void update();

  glm::vec2 mouseDelta() const { return cursorDelta; }
  float scrollSteps() const { return frameScroll; }
  bool isOrbiting() const; // left button
  bool isPanning() const;  // right button, or Shift + left button

private:
  GLFWwindow *window = nullptr;
  glm::vec2 cursor{0.0F, 0.0F};
  glm::vec2 cursorDelta{0.0F, 0.0F};
  float pendingScroll = 0.0F; // added up by GLFW's callback between updates
  float frameScroll = 0.0F;
};

} // namespace rubblesim
