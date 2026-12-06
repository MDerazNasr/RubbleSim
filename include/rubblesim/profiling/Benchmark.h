#pragma once

#include "rubblesim/profiling/FrameProfile.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace rubblesim {

// One measured tick of a benchmark (P8.2): where the time went, and how
// much work there was. In a drawing benchmark a frame is one tick: step,
// then draw; in a headless one the frame is the step alone.
struct BenchmarkSample {
  std::uint64_t tick = 0;         // the world's tick after the step
  double frameSeconds = 0.0;      // the whole frame
  FrameSections sections;         // simulation, broadphase, contacts, render
  std::size_t activeObjects = 0;  // free and awake
  std::size_t candidatePairs = 0; // the broadphase's pairs (box engine)
  std::size_t contacts = 0;       // touching pairs after this step
  std::size_t drawCalls = 0;      // 0 when headless
};

// Collects a benchmark's samples, dropping the warm-up (P8.2): the first
// ticks of any run are slower (caches cold, memory being allocated, the
// driver compiling shaders, the CPU raising its clock) and say nothing about
// steady running.
class BenchmarkRecorder {
public:
  explicit BenchmarkRecorder(std::uint64_t warmupTicks) : warmup(warmupTicks) {}

  // Call once per tick; the first `warmup` calls are counted and dropped.
  void record(const BenchmarkSample &sample);

  const std::vector<BenchmarkSample> &samples() const { return kept; }
  std::uint64_t discarded() const { return dropped; }

  // Mean frame and simulation time of the kept samples, in seconds; 0 with
  // none. (P8.4 adds percentiles.)
  double meanFrameSeconds() const;
  double meanSimulationSeconds() const;

private:
  std::uint64_t warmup;
  std::uint64_t dropped = 0;
  std::vector<BenchmarkSample> kept;
};

} // namespace rubblesim
