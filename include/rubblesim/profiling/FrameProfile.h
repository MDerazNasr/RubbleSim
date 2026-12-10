#pragma once

#include <cstddef>
#include <vector>

namespace rubblesim {

// The last few hundred values of one timing, in seconds (P5.10): a ring
// buffer. It holds at most `capacity` values; once full, each new value
// replaces the oldest, so memory never grows and nothing is ever moved.
class FrameTimeHistory {
public:
  // 240 frames: 4 seconds at 60 frames a second.
  static constexpr std::size_t kDefaultCapacity = 240;

  // Throws std::invalid_argument for a capacity of 0.
  explicit FrameTimeHistory(std::size_t capacity = kDefaultCapacity);

  void push(double seconds);
  void clear();

  std::size_t size() const { return count; }
  std::size_t capacity() const { return slots.size(); }

  // Each is 0 while the history is empty.
  double latest() const;  // the newest value
  double average() const; // mean of the values held
  double worst() const;   // the largest value held

  // The values held, oldest first, in milliseconds, for a graph. Reuses
  // `out`'s memory.
  void copyMilliseconds(std::vector<float> &out) const;

private:
  std::vector<double> slots; // `capacity` places, filled in turn
  std::size_t next = 0;      // where the next value goes
  std::size_t count = 0;     // how many places hold a value
};

// Where one frame's time went (P5.10), in seconds.
struct FrameSections {
  double simulationSeconds = 0.0; // all of this frame's world steps
  double broadphaseSeconds = 0.0; // the part spent finding pairs
  double contactSeconds = 0.0;    // the part spent on contacts
  double renderSeconds = 0.0;     // building and sending the draw calls
  double exportSeconds = 0.0;     // writing a frame's files (P9.9)
  // Whether the engine reported its broadphase and contact time (the box
  // engine does; MuJoCo does those inside one call we can't split).
  bool phasesMeasured = false;
};

// A history of each timing the panel shows.
struct FrameProfile {
  FrameTimeHistory frame; // time from one frame's start to the next
  FrameTimeHistory simulation;
  FrameTimeHistory broadphase;
  FrameTimeHistory contacts;
  FrameTimeHistory render;
  // Whether any recorded frame measured the broadphase and contact parts.
  bool phasesMeasured = false;

  void record(double frameSeconds, const FrameSections &sections);
  void clear();
};

} // namespace rubblesim
