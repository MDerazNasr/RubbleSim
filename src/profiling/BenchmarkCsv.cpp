#include "rubblesim/profiling/BenchmarkCsv.h"

#include "rubblesim/profiling/BenchmarkSummary.h"

#include <cstdio>

namespace rubblesim {

std::string csvField(std::string_view text) {
  if (text.find_first_of(",\"\r\n") == std::string_view::npos) {
    return std::string(text);
  }
  std::string quoted = "\"";
  for (const char c : text) {
    quoted += c;
    if (c == '"') {
      quoted += '"'; // a quote inside is written twice
    }
  }
  return quoted + "\"";
}

void writeBenchmarkCsv(std::ostream &out, const BenchmarkInfo &info,
                       std::span<const BenchmarkSample> samples) {
  out << kBenchmarkCsvHeader << "\n";
  // The same for every row: worked out once.
  const std::string tail = csvField(info.engine) + "," + csvField(info.mode) +
                           "," + csvField(info.buildType) + "," +
                           csvField(info.hardware);
  const std::string scenario = csvField(info.scenario);
  const auto ms = [](double seconds) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.3f", seconds * 1000.0);
    return std::string(text);
  };
  std::size_t frame = 0;
  for (const BenchmarkSample &s : samples) {
    out << frame++ << "," << ms(s.frameSeconds) << ","
        << ms(s.sections.simulationSeconds) << ","
        << ms(s.sections.broadphaseSeconds) << ","
        << ms(s.sections.contactSeconds) << "," << ms(s.sections.renderSeconds)
        << "," << ms(s.sections.exportSeconds) << "," << s.activeObjects << ","
        << s.candidatePairs << "," << s.contacts << ",0," << s.drawCalls << ","
        << scenario << "," << info.seed << "," << s.tick << "," << tail << "\n";
  }
}

void writeSummaryCsv(std::ostream &out, const BenchmarkInfo &info,
                     std::size_t objects, const BenchmarkSummary &s,
                     bool withHeader) {
  if (withHeader) {
    out << kSummaryCsvHeader << "\n";
  }
  char numbers[256];
  std::snprintf(numbers, sizeof(numbers),
                "%zu,%.1f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.1f,%.1f,%.1f,"
                "%.1f",
                s.frames, s.averageFps, s.p50FrameMs, s.p95FrameMs,
                s.maxFrameMs, s.meanSimulationMs, s.meanBroadphaseMs,
                s.meanContactMs, s.meanRenderMs, s.meanContactPairs,
                s.meanCandidates, s.meanActive, s.meanDrawCalls);
  out << csvField(info.scenario) << "," << objects << "," << info.seed << ","
      << csvField(info.engine) << "," << csvField(info.mode) << ","
      << csvField(info.buildType) << "," << csvField(info.hardware) << ","
      << numbers << "\n";
}

} // namespace rubblesim
