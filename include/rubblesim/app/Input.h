#pragma once

#include <glm/vec2.hpp>

#include <vector>

struct GLFWwindow;

namespace rubblesim {

// Mouse and key state for one window. Call update() once per frame, after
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

  // True once per press: if the key went down since the last update (GLFW key
  // codes, such as GLFW_KEY_SPACE).
  bool wasPressed(int key) const;
  // The same, or held down long enough to repeat (the system's key repeat):
  // for keys that act again while held, like scrubbing a replay.
  bool wasPressedOrRepeated(int key) const;

private:
  GLFWwindow *window = nullptr;
  glm::vec2 cursor{0.0F, 0.0F};
  glm::vec2 cursorDelta{0.0F, 0.0F};
  float pendingScroll = 0.0F; // added up by GLFW's callback between updates
  float frameScroll = 0.0F;
  // Keys pressed between updates, collected by GLFW's key callback; then the
  // ones pressed in the last frame.
  std::vector<int> pendingPresses;
  std::vector<int> framePresses;
  std::vector<int> pendingRepeats; // the same, for repeats
  std::vector<int> frameRepeats;
};

} // namespace rubblesim
