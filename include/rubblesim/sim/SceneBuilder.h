#pragma once

#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/World.h"

#include <glm/vec3.hpp>

#include <string>
#include <vector>

namespace rubblesim {

// A world ready to run, and the colour to draw each object (by id). Colours are
// only for drawing, so the world doesn't hold them.
struct Scene {
  World world;
  std::vector<glm::vec3> colors;
  // Each object's texture name, by id (P7.2); missing or empty: none.
  std::vector<std::string> textures;
  // Each object's texture repeat size in metres, by id (P7.6): 0 (or
  // missing) maps the texture onto the shape's layout; above 0 repeats it
  // across the surface every that many metres (floors, walls).
  std::vector<float> tileMetres;
  // Flat pictures that are only drawn (P7.6): windows, doors, the rug. Each
  // is a 1 x 1 square scaled by its transform, facing its local +z.
  struct Decal {
    std::string texture;
    Transform transform;
  };
  std::vector<Decal> decals;
  // Draw the robot model behind the pusher's blade (P7.7).
  bool drawRobot = false;
  // Problems worth telling the user, such as rubble that found no room.
  std::vector<std::string> warnings;
};

// Builds the world a scenario describes: floor, four walls, the listed objects,
// the generated objects (placed from the seed), then the pusher. The same
// scenario always builds the same world.
Scene buildScene(const Scenario &scenario);

} // namespace rubblesim
