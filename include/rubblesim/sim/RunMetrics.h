#pragma once

#include "rubblesim/sim/Contact.h"
#include "rubblesim/sim/Object.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace rubblesim {

// The touching pairs among a set of contacts (P7.15): engines can report
// several contact points for one pair, which count once. Pairs touching a
// static or kinematic object are counted apart from pairs of free objects,
// which make the contact graph.
struct PairCounts {
  std::size_t all = 0;         // every touching pair
  std::size_t betweenFree = 0; // both objects free: the graph's links
};
PairCounts countPairs(std::span<const Object> objects,
                      std::span<const Contact> contacts);

// How dense a contact graph is: its links over the most it could have,
// n (n - 1) / 2 for n objects; 0 for fewer than two objects.
double graphDensity(std::size_t links, std::size_t objects);

// A scenario run's measurements (P7.15), recorded after every step: object
// counts, contact pairs now and at their peak, how far things moved, and how
// connected the free objects are. (Settling time and path clearance have
// their own trackers: SettleTimer and OccupancyGrid::clearance.)
class RunMetrics {
public:
  // After each step. The first call remembers where everything starts.
  void record(std::span<const Object> objects,
              std::span<const Contact> contacts, double timeSeconds);
  void reset() { *this = RunMetrics(); }

  std::size_t freeCount() const { return start.size(); }
  std::size_t staticCount() const { return statics; }
  PairCounts pairsNow() const { return now; }
  std::size_t peakPairs() const { return peak; }
  double peakSeconds() const { return peakTime; }

  // Free objects' straight-line distance from their start, in metres.
  struct Displacement {
    double total = 0.0;
    double mean = 0.0;
    double most = 0.0;
    std::uint32_t mostId = 0; // the object that moved most
  };
  Displacement displacement() const { return moved; }

  // The report's lines, e.g. "metrics    contacts 10 pairs now, peak 23 at
  // 2.15 s".
  std::vector<std::string> describe() const;

private:
  struct Start {
    std::uint32_t id;
    glm::vec3 position;
  };
  std::vector<Start> start;
  bool started = false;
  std::size_t statics = 0;
  PairCounts now;
  std::size_t peak = 0;
  double peakTime = 0.0;
  Displacement moved;
};

} // namespace rubblesim
