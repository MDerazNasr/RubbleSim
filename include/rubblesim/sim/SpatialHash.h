#pragma once

#include "rubblesim/sim/Aabb.h"
#include "rubblesim/sim/Broadphase.h"
#include "rubblesim/sim/Object.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace rubblesim {

// The fast broadphase: finds the same pairs as bruteForcePairs (overlapping
// bounds, can interact, sorted) without checking every pair.
//
// Space is cut into cubes ("cells") of side cellSize. Each object is listed in
// every cell its bounds touch. Two objects can only overlap if they share a
// cell, so only objects in the same cell are compared. With objects about the
// size of a cell, each cell holds a few objects and the work grows with the
// number of objects, not with its square.
//
// Cells are named by their whole-number coordinates (cell x = floor(x /
// cellSize), and so on), packed into one 64-bit key. There is no table of
// cells: the (key, object) entries are sorted, which puts each cell's objects
// next to each other. Sorting also makes the result independent of memory
// addresses, so it is deterministic.
//
// Objects that would fill more than kMaxCellsPerObject cells (the floor slab,
// long walls with small cells) are kept out of the grid and checked against
// every object directly: a few big objects cost far less that way than
// thousands of cell entries each.
class SpatialHash {
public:
  static constexpr std::size_t kMaxCellsPerObject = 64;

  // What the last findPairs call did, for tests and the debug panel.
  struct Stats {
    std::size_t cellEntries = 0;   // (cell, object) entries in the grid
    std::size_t occupiedCells = 0; // distinct cells holding something
    std::size_t largeObjects = 0;  // objects kept out of the grid
    std::size_t candidates = 0;    // pairs compared exactly
  };

  // One cell that held something in the last findPairs call (P5.5).
  struct Cell {
    glm::ivec3 coord{0, 0, 0}; // whole-number cell coordinates
    std::uint32_t objects = 0; // how many objects were listed in it
  };

  // cellSize in metres; about the size of a typical object works best.
  explicit SpatialHash(float cellSize = 1.0F);

  // Every pair whose bounds overlap (touching counts) and that can interact,
  // sorted, each once: exactly what bruteForcePairs returns.
  std::vector<ObjectPair> findPairs(std::span<const Object> objects);

  float cellSize() const { return size; }
  const Stats &stats() const { return lastStats; }

  // The cells that held something in the last findPairs call, in key order
  // (sorted by x, then y, then z), each once. Large objects kept out of the
  // grid are in none. Valid until the next findPairs call.
  std::span<const Cell> occupiedCells() const { return occupied; }

  // The space a cell covers: from coord x cellSize to (coord + 1) x cellSize.
  static Aabb cellBounds(const glm::ivec3 &coord, float cellSize);

private:
  struct Entry {
    std::uint64_t cell = 0;
    std::uint32_t object = 0;
  };

  float size;
  // Kept between calls so each step reuses the memory instead of allocating.
  std::vector<Entry> entries;
  std::vector<std::uint32_t> large;
  std::vector<Cell> occupied;
  Stats lastStats;
};

} // namespace rubblesim
