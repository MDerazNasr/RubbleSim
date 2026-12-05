#include "rubblesim/sim/SpatialHash.h"

#include <glm/common.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace rubblesim {

namespace {

// Each cell coordinate gets 21 bits of the 64-bit key: -2^20 to 2^20 - 1. With
// 1 m cells that is ±1,000 km; anything further out is clamped into the edge
// cells, which only costs speed, never a missed pair.
constexpr std::int64_t kCoordLimit = (std::int64_t{1} << 20) - 1;

using CellCoord = glm::vec<3, std::int64_t>;

// The cell containing a point. floor, not a cast: a cast rounds towards zero,
// which would put -0.5 in cell 0 along with +0.5.
CellCoord cellOf(const glm::vec3 &point, float cellSize) {
  const auto coord = [cellSize](float value) {
    const double cell = std::floor(static_cast<double>(value) / cellSize);
    return static_cast<std::int64_t>(
        std::clamp(cell, static_cast<double>(-kCoordLimit),
                   static_cast<double>(kCoordLimit)));
  };
  return {coord(point.x), coord(point.y), coord(point.z)};
}

// Packs three cell coordinates into one number. Shifting each up by 2^20
// makes it 0 or more, so it fits in its 21 bits without a sign.
std::uint64_t packCell(std::int64_t x, std::int64_t y, std::int64_t z) {
  const auto bits = [](std::int64_t value) {
    return static_cast<std::uint64_t>(value + kCoordLimit + 1);
  };
  return (bits(x) << 42U) | (bits(y) << 21U) | bits(z);
}

// How many cells the box from cell `low` to cell `high` covers, stopping
// once it passes `limit` (a far-flung object could otherwise overflow).
std::uint64_t cellCount(const CellCoord &low, const CellCoord &high,
                        std::uint64_t limit) {
  std::uint64_t count = 1;
  for (int axis = 0; axis < 3; ++axis) {
    count *= static_cast<std::uint64_t>(high[axis] - low[axis] + 1);
    if (count > limit) {
      return limit + 1;
    }
  }
  return count;
}

// The reverse of packCell: the cell coordinates back from a key.
glm::ivec3 unpackCell(std::uint64_t key) {
  constexpr std::uint64_t kMask = (std::uint64_t{1} << 21U) - 1;
  const auto coord = [](std::uint64_t bits) {
    return static_cast<int>(static_cast<std::int64_t>(bits) - kCoordLimit - 1);
  };
  return {coord((key >> 42U) & kMask), coord((key >> 21U) & kMask),
          coord(key & kMask)};
}

ObjectPair orderedPair(std::uint32_t a, std::uint32_t b) {
  return a < b ? ObjectPair{a, b} : ObjectPair{b, a};
}

// The narrow check every candidate pair gets: the same as the brute force.
bool isPair(const Object &a, const Object &b) {
  return canInteract(a, b) && overlaps(a.bounds, b.bounds);
}

} // namespace

SpatialHash::SpatialHash(float cellSize) : size(cellSize) {
  if (!(cellSize > 0.0F)) {
    throw std::invalid_argument("SpatialHash: cell size must be positive");
  }
}

std::vector<ObjectPair>
SpatialHash::findPairs(std::span<const Object> objects) {
  entries.clear();
  large.clear();
  occupied.clear();
  lastStats = {};

  // 1. Insert: list each object in every cell its bounds touch.
  for (const Object &object : objects) {
    const CellCoord low = cellOf(object.bounds.min, size);
    const CellCoord high = cellOf(object.bounds.max, size);
    if (cellCount(low, high, kMaxCellsPerObject) > kMaxCellsPerObject) {
      large.push_back(object.id);
      continue;
    }
    for (std::int64_t x = low.x; x <= high.x; ++x) {
      for (std::int64_t y = low.y; y <= high.y; ++y) {
        for (std::int64_t z = low.z; z <= high.z; ++z) {
          entries.push_back({packCell(x, y, z), object.id});
        }
      }
    }
  }

  // 2. Sort by cell, then object: each cell's objects end up side by side,
  //    in id order.
  std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) {
    return a.cell != b.cell ? a.cell < b.cell : a.object < b.object;
  });

  // 3. Compare the objects within each cell.
  std::vector<ObjectPair> pairs;
  for (std::size_t start = 0; start < entries.size();) {
    std::size_t end = start + 1;
    while (end < entries.size() && entries[end].cell == entries[start].cell) {
      ++end;
    }
    ++lastStats.occupiedCells;
    occupied.push_back({unpackCell(entries[start].cell),
                        static_cast<std::uint32_t>(end - start)});
    for (std::size_t i = start; i < end; ++i) {
      for (std::size_t j = i + 1; j < end; ++j) {
        ++lastStats.candidates;
        const Object &a = objects[entries[i].object];
        const Object &b = objects[entries[j].object];
        if (isPair(a, b)) {
          pairs.push_back(orderedPair(a.id, b.id));
        }
      }
    }
    start = end;
  }

  // 4. Large objects against everything (other large objects once).
  for (std::size_t i = 0; i < large.size(); ++i) {
    const Object &big = objects[large[i]];
    for (const Object &other : objects) {
      // `large` was filled in id order, so it is sorted.
      const bool otherIsLarge =
          std::binary_search(large.begin(), large.end(), other.id);
      if (other.id == big.id || (otherIsLarge && other.id < big.id)) {
        continue;
      }
      ++lastStats.candidates;
      if (isPair(big, other)) {
        pairs.push_back(orderedPair(big.id, other.id));
      }
    }
  }

  // 5. Two objects sharing several cells were found once per shared cell:
  //    sort, then drop the repeats.
  std::sort(pairs.begin(), pairs.end());
  pairs.erase(std::unique(pairs.begin(), pairs.end()), pairs.end());

  lastStats.cellEntries = entries.size();
  lastStats.largeObjects = large.size();
  return pairs;
}

Aabb SpatialHash::cellBounds(const glm::ivec3 &coord, float cellSize) {
  const glm::vec3 low = glm::vec3(coord) * cellSize;
  return {low, low + glm::vec3(cellSize)};
}

} // namespace rubblesim
