#pragma once

#include <cstdint>
#include <ostream>
#include <span>
#include <string>
#include <vector>

namespace rubblesim {

// What each file of an export run cost (P9.11): how long it took to make
// and write, and how big it is. Written as export_stats.csv beside the
// export, so the cost of each output can be compared and tracked.

struct ExportTiming {
  std::uint64_t frame = 0;
  std::string kind; // "rgb", ... as in kFrameOutputs, or "sensor_render"
  double milliseconds = 0.0;
  std::uintmax_t bytes = 0; // 0 for steps that write no file
};

// One row per timing, under the header "frame,kind,ms,bytes"; times in
// milliseconds to the microsecond.
void writeExportStatsCsv(std::ostream &out,
                         std::span<const ExportTiming> timings);

// Each kind's totals, in the order kinds first appear.
struct ExportKindSummary {
  std::string kind;
  std::size_t files = 0;
  double meanMilliseconds = 0.0;
  double maxMilliseconds = 0.0;
  std::uintmax_t totalBytes = 0;
};
std::vector<ExportKindSummary>
summariseExport(std::span<const ExportTiming> timings);

} // namespace rubblesim
