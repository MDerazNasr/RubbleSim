#pragma once

#include "rubblesim/profiling/Benchmark.h"

#include <cstdint>
#include <ostream>
#include <span>
#include <string>
#include <string_view>

namespace rubblesim {

// What a benchmark ran on, written on every row of its CSV (P8.3) so rows
// from different runs can be mixed in one table and still be told apart.
struct BenchmarkInfo {
  std::string scenario;
  std::uint64_t seed = 0;
  std::string engine;    // "box" or "mujoco"
  std::string mode;      // "headless" or "drawn"
  std::string buildType; // "debug" or "optimised"
  std::string hardware;  // CPU, and the GPU when drawn
};

// The CSV's columns, in order.
inline constexpr std::string_view kBenchmarkCsvHeader =
    "frame,total_ms,simulation_ms,broadphase_ms,contact_ms,render_ms,"
    "export_ms,active,candidates,contact_pairs,dirty,draw_calls,scenario,seed,"
    "tick,engine,mode,build_type,hardware";

// One field: as is, or in double quotes (inner quotes doubled) when it holds
// a comma, a quote or a line break, the standard CSV rule (RFC 4180).
std::string csvField(std::string_view text);

// The header, then one row per sample: `frame` counts measured frames from
// 0; times in milliseconds with microsecond precision. export_ms and dirty
// are 0 until Phase 9 adds map export (the columns are there so later
// tables line up).
void writeBenchmarkCsv(std::ostream &out, const BenchmarkInfo &info,
                       std::span<const BenchmarkSample> samples);

} // namespace rubblesim
