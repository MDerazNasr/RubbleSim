#include "rubblesim/export/ExportStats.h"

#include <algorithm>
#include <cstdio>

namespace rubblesim {

void writeExportStatsCsv(std::ostream &out,
                         std::span<const ExportTiming> timings) {
  out << "frame,kind,ms,bytes\n";
  for (const ExportTiming &t : timings) {
    char ms[32];
    std::snprintf(ms, sizeof(ms), "%.3f", t.milliseconds);
    out << t.frame << "," << t.kind << "," << ms << "," << t.bytes << "\n";
  }
}

std::vector<ExportKindSummary>
summariseExport(std::span<const ExportTiming> timings) {
  std::vector<ExportKindSummary> kinds;
  for (const ExportTiming &t : timings) {
    auto found = std::find_if(
        kinds.begin(), kinds.end(),
        [&t](const ExportKindSummary &k) { return k.kind == t.kind; });
    if (found == kinds.end()) {
      kinds.push_back({t.kind});
      found = kinds.end() - 1;
    }
    // The running mean: the old mean moved a share of the way to the new
    // value, so no separate sum is needed.
    ++found->files;
    found->meanMilliseconds += (t.milliseconds - found->meanMilliseconds) /
                               static_cast<double>(found->files);
    found->maxMilliseconds = std::max(found->maxMilliseconds, t.milliseconds);
    found->totalBytes += t.bytes;
  }
  return kinds;
}

} // namespace rubblesim
