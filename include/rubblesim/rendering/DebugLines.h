#pragma once

#include "rubblesim/sim/Aabb.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <vector>

namespace rubblesim {

// Where a debug line is drawn: in the scene (hidden behind objects in front
// of it) or on top of everything (seen through objects, for things inside or
// behind them, like contacts between two crates).
enum class DebugLayer { Scene, OnTop };

// One end of a debug line, as the GPU receives it.
struct DebugVertex {
  glm::vec3 position{0.0F, 0.0F, 0.0F}; // world space
  glm::vec3 color{1.0F, 1.0F, 1.0F};
};

// A frame's debug drawing: coloured line segments in world space, collected
// from anywhere during the frame and drawn together in one call (a "batch").
// Every pair of vertices is one line. No OpenGL here: building the lines is
// plain code and unit tested; DebugLineBuffer uploads and draws them.
class DebugLines {
public:
  void line(const glm::vec3 &from, const glm::vec3 &to, const glm::vec3 &color,
            DebugLayer layer = DebugLayer::Scene);

  // Forgets every line, keeping the memory for the next frame.
  void clear() {
    vertices.clear();
    topVertices.clear();
  }

  // Lines in both layers.
  std::size_t lineCount() const {
    return (vertices.size() + topVertices.size()) / 2;
  }
  const std::vector<DebugVertex> &
  data(DebugLayer layer = DebugLayer::Scene) const {
    return layer == DebugLayer::Scene ? vertices : topVertices;
  }

private:
  std::vector<DebugVertex> vertices;    // DebugLayer::Scene
  std::vector<DebugVertex> topVertices; // DebugLayer::OnTop
};

// The 12 edges of an axis-aligned box.
void addBox(DebugLines &lines, const Aabb &box, const glm::vec3 &color);

// Axes from `origin` along the world's x, y and z, `length` metres long: x
// red, y green, z blue. The usual first thing a debug drawer shows, to check
// which way is which.
void addAxes(DebugLines &lines, const glm::vec3 &origin, float length);

} // namespace rubblesim
