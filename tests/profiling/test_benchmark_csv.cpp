// P8.3: the benchmark's CSV.
#include "rubblesim/profiling/BenchmarkCsv.h"
#include "rubblesim/profiling/BenchmarkSummary.h"

#include <doctest/doctest.h>

#include <sstream>
#include <vector>

using rubblesim::csvField;

TEST_CASE("CSV fields are quoted only when they must be") {
  CHECK(csvField("Benchmark 100") == "Benchmark 100");
  CHECK(csvField("") == "");
  CHECK(csvField("Apple M4, 10 cores") == "\"Apple M4, 10 cores\"");
  CHECK(csvField("the \"big\" one") == "\"the \"\"big\"\" one\"");
  CHECK(csvField("two\nlines") == "\"two\nlines\"");
}

TEST_CASE("The CSV: a header, then one row per measured frame") {
  rubblesim::BenchmarkInfo info;
  info.scenario = "Bench, small";
  info.seed = 1050;
  info.engine = "box";
  info.mode = "drawn";
  info.buildType = "debug";
  info.hardware = "Test CPU (4 cores); Test GPU";
  std::vector<rubblesim::BenchmarkSample> samples(2);
  samples[0].tick = 121;
  samples[0].frameSeconds = 0.0021;
  samples[0].sections.simulationSeconds = 0.0004567;
  samples[0].sections.broadphaseSeconds = 0.0001;
  samples[0].sections.contactSeconds = 0.0002;
  samples[0].sections.renderSeconds = 0.0016;
  samples[0].activeObjects = 7;
  samples[0].candidatePairs = 30;
  samples[0].contacts = 12;
  samples[0].drawCalls = 58;
  samples[1].tick = 122;

  std::ostringstream out;
  rubblesim::writeBenchmarkCsv(out, info, samples);
  std::istringstream lines(out.str());
  std::string header;
  std::string first;
  std::string second;
  std::string extra;
  std::getline(lines, header);
  std::getline(lines, first);
  std::getline(lines, second);
  CHECK_FALSE(std::getline(lines, extra));
  CHECK(header == rubblesim::kBenchmarkCsvHeader);
  CHECK(first == "0,2.100,0.457,0.100,0.200,1.600,0.000,7,30,12,0,58,"
                 "\"Bench, small\",1050,121,box,drawn,debug,"
                 "Test CPU (4 cores); Test GPU");
  CHECK(second.starts_with("1,0.000,0.000,0.000,0.000,0.000,0.000,0,0,0,0,0,"));
  CHECK(second.ends_with(",122,box,drawn,debug,Test CPU (4 cores); Test GPU"));
  // Every row has as many fields as the header (counting outside quotes).
  const auto fields = [](const std::string &row) {
    int count = 1;
    bool quoted = false;
    for (const char c : row) {
      quoted = c == '"' ? !quoted : quoted;
      count += !quoted && c == ',';
    }
    return count;
  };
  CHECK(fields(first) == fields(header));
  CHECK(fields(second) == fields(header));
}

TEST_CASE("No samples: just the header") {
  std::ostringstream out;
  rubblesim::writeBenchmarkCsv(out, {}, {});
  CHECK(out.str() == std::string(rubblesim::kBenchmarkCsvHeader) + "\n");
}

TEST_CASE("A run's summary as one CSV row") {
  rubblesim::BenchmarkInfo info;
  info.scenario = "Benchmark 50";
  info.seed = 1050;
  info.engine = "box";
  info.mode = "headless";
  info.buildType = "optimised";
  info.hardware = "CPU, fast"; // a comma: quoted
  rubblesim::BenchmarkSummary summary;
  summary.frames = 1200;
  summary.averageFps = 4321.04;
  summary.p50FrameMs = 0.2;
  summary.p95FrameMs = 0.31234;
  summary.maxFrameMs = 1.5;
  summary.meanSimulationMs = 0.25;
  summary.meanContactPairs = 12.34;
  std::ostringstream out;
  rubblesim::writeSummaryCsv(out, info, 50, summary);
  CHECK(out.str() ==
        std::string(rubblesim::kSummaryCsvHeader) +
            "\nBenchmark 50,50,1050,box,headless,optimised,\"CPU, fast\","
            "1200,4321.0,0.200,0.312,1.500,0.250,0.000,0.000,0.000,12.3,0.0,"
            "0.0,0.0\n");
  std::ostringstream rowOnly;
  rubblesim::writeSummaryCsv(rowOnly, info, 50, summary, false);
  CHECK(rowOnly.str().starts_with("Benchmark 50,50,"));
}
