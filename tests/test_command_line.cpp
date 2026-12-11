#include "rubblesim/CommandLine.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

using rubblesim::ParsedCommandLine;

namespace {

ParsedCommandLine parse(std::initializer_list<std::string_view> words) {
  const std::vector<std::string_view> args(words);
  return rubblesim::parseCommandLine(args);
}

} // namespace

TEST_CASE("No arguments means a window on the demo scene") {
  const ParsedCommandLine parsed = parse({});

  CHECK(parsed.error.empty());
  CHECK_FALSE(parsed.options.scenario);
  CHECK_FALSE(parsed.options.headless);
}

TEST_CASE("A headless run with a scenario, seed and ticks") {
  const ParsedCommandLine parsed =
      parse({"--scenario", "configs/a.json", "--seed", "7", "--headless",
             "--ticks", "600"});

  REQUIRE(parsed.error.empty());
  CHECK(parsed.options.scenario == std::filesystem::path("configs/a.json"));
  CHECK(parsed.options.seed == 7U);
  CHECK(parsed.options.headless);
  CHECK(parsed.options.ticks == 600);
}

TEST_CASE("A screenshot with a view, ticks and the panel") {
  const ParsedCommandLine parsed =
      parse({"--screenshot", "out.ppm", "--view", "20", "-35.5", "8", "--ticks",
             "120", "--panel"});

  REQUIRE(parsed.error.empty());
  REQUIRE(parsed.options.view);
  CHECK(parsed.options.view->y == doctest::Approx(-35.5F));
  CHECK(parsed.options.ticks == 120);
  CHECK(parsed.options.panel);
}

TEST_CASE("A determinism check needs ticks and runs on its own") {
  const ParsedCommandLine parsed =
      parse({"--scenario", "configs/a.json", "--check-determinism", "--ticks",
             "600"});
  REQUIRE(parsed.error.empty());
  CHECK(parsed.options.checkDeterminism);
  CHECK(parsed.options.ticks == 600);

  CHECK(parse({"--check-determinism"}).error ==
        "--check-determinism needs --ticks N: how long to run");
  CHECK(parse({"--check-determinism", "--ticks", "5", "--headless"}).error ==
        "--check-determinism can't be used with --headless or --screenshot");
  CHECK(rubblesim::usageText().find("--check-determinism") !=
        std::string::npos);
}

TEST_CASE("A run can be recorded, with a window or headless") {
  const ParsedCommandLine parsed =
      parse({"--scenario", "configs/a.json", "--record", "run.json",
             "--headless", "--ticks", "60"});
  REQUIRE(parsed.error.empty());
  CHECK(parsed.options.record == std::filesystem::path("run.json"));
  CHECK(parse({"--record", "run.json"}).error.empty()); // the live app

  CHECK(parse({"--record"}).error == "--record needs a file name");
  CHECK(parse({"--record", "r.json", "--screenshot", "a.ppm"}).error ==
        "--record works with a window or --headless only");
  CHECK(parse({"--record", "r.json", "--check-determinism", "--ticks", "5"})
            .error == "--record works with a window or --headless only");
}

TEST_CASE("A recording can be replayed; it brings its own scenario") {
  const ParsedCommandLine parsed = parse({"--replay", "run.json"});
  REQUIRE(parsed.error.empty());
  CHECK(parsed.options.replay == std::filesystem::path("run.json"));
  // Headless needs no --ticks: it plays to the end of the recording.
  CHECK(parse({"--replay", "run.json", "--headless"}).error.empty());
  CHECK(parse({"--replay", "r.json", "--screenshot", "a.ppm", "--ticks", "9"})
            .error.empty());
  CHECK(parse({"--replay", "r.json", "--headless", "--record", "b.json"})
            .error.empty());

  const std::string own = "--replay brings its own scenario and seed: leave "
                          "out --scenario and --seed";
  CHECK(parse({"--replay", "r.json", "--scenario", "a.json"}).error == own);
  CHECK(parse({"--replay"}).error == "--replay needs a file name");
  CHECK(parse({"--headless"}).error ==
        "--headless needs --ticks N: how long to run");
}

TEST_CASE("A replay can jump to a tick after running") {
  const ParsedCommandLine parsed =
      parse({"--replay", "r.json", "--headless", "--seek", "130"});
  REQUIRE(parsed.error.empty());
  REQUIRE(parsed.options.seeks.size() == 1);
  CHECK(parsed.options.seeks[0] == 130U);
  // Several jumps, in order.
  const ParsedCommandLine walk = parse(
      {"--replay", "r.json", "--headless", "--seek", "500", "--seek", "20"});
  REQUIRE(walk.error.empty());
  CHECK(walk.options.seeks == std::vector<std::uint64_t>{500, 20});
  CHECK(parse({"--replay", "r.json", "--screenshot", "a.ppm", "--ticks", "600",
               "--seek", "150"})
            .error.empty());
  const std::string needs =
      "--seek needs --replay, and --headless or --screenshot";
  CHECK(parse({"--replay", "r.json", "--seek", "5"}).error == needs);
  CHECK(parse({"--headless", "--ticks", "5", "--seek", "5"}).error == needs);
  CHECK(parse({"--replay", "r.json", "--headless", "--seek", "-3"}).error ==
        "--seek needs a tick: a whole number of 0 or more");
}

TEST_CASE("Help can be asked for either way") {
  CHECK(parse({"-h"}).options.help);
  CHECK(parse({"--help"}).options.help);
  CHECK(rubblesim::usageText().find("--headless") != std::string::npos);
}

TEST_CASE("Malformed values are errors") {
  CHECK(parse({"--scenario", "a.json", "--seed", "12abc"}).error ==
        "--seed needs a whole number of 0 or more");
  CHECK(parse({"--scenario", "a.json", "--seed", "-1"}).error ==
        "--seed needs a whole number of 0 or more");
  CHECK(parse({"--headless", "--ticks"}).error ==
        "--ticks needs a whole number of 0 or more");
  CHECK(parse({"--scenario"}).error == "--scenario needs a file name");
  CHECK(parse({"--scenario", "--headless"}).error ==
        "--scenario needs a file name");
  CHECK(parse({"--screenshot", "a.ppm", "--view", "1", "2"}).error ==
        "--view needs three numbers: yaw pitch distance");
}

TEST_CASE("Unknown options are errors") {
  CHECK(parse({"--seeed", "4"}).error == "unknown option '--seeed'");
}

TEST_CASE("Combinations that make no sense are errors") {
  CHECK(parse({"--headless"}).error ==
        "--headless needs --ticks N: how long to run");
  CHECK(parse({"--ticks", "10"}).error ==
        "--ticks needs --headless, --screenshot, --video, "
        "--check-determinism or --benchmark");
  CHECK(parse({"--seed", "3"}).error ==
        "--seed needs --scenario: the demo scene has no seed");
  CHECK(parse({"--headless", "--ticks", "1", "--screenshot", "a.ppm"}).error ==
        "--headless and --screenshot can't be used together");
  CHECK(parse({"--panel"}).error ==
        "--view and --panel only apply to --screenshot or --video");
}

TEST_CASE("Overlays are switched on and off by name, in order") {
  using rubblesim::Overlay;
  const ParsedCommandLine parsed =
      parse({"--show", "grid", "--hide", "labels", "--hide", "grid"});
  REQUIRE(parsed.error.empty());
  const std::vector<std::pair<Overlay, bool>> expected{
      {Overlay::GridCells, true},
      {Overlay::Labels, false},
      {Overlay::GridCells, false}};
  CHECK(parsed.options.overlayChanges == expected);

  CHECK(parse({"--show", "sparkles"}).error ==
        "--show needs an overlay: bounds, contacts, graph, velocity, trails, "
        "grid, labels, axes, occupancy, sensor, or debug for the everyday set");
  CHECK(parse({"--hide"}).error.starts_with("--hide needs an overlay"));
}

TEST_CASE("--pixel sets the pixel look's rows; 0 turns it off") {
  REQUIRE(parse({"--pixel", "180"}).error.empty());
  CHECK(parse({"--pixel", "180"}).options.pixelHeight == 180);
  CHECK(parse({"--pixel", "0"}).options.pixelHeight == 0);
  CHECK_FALSE(parse({}).options.pixelHeight);
  CHECK(parse({"--pixel", "-3"}).error ==
        "--pixel needs a number of rows, 0 or more");
  CHECK(parse({"--pixel", "lots"}).error ==
        "--pixel needs a number of rows, 0 or more");
  CHECK(parse({"--pixel"}).error ==
        "--pixel needs a number of rows, 0 or more");
}

TEST_CASE("--headless with a scenario may leave out --ticks: run_seconds") {
  // The scenario may say how long its scripted run lasts (P7.14); the app
  // checks that it does.
  const ParsedCommandLine parsed =
      parse({"--scenario", "a.json", "--headless"});
  CHECK(parsed.error.empty());
  CHECK_FALSE(parsed.options.ticks);
}

TEST_CASE("--benchmark: a scenario, on its own, with an optional warm-up") {
  const ParsedCommandLine drawn =
      parse({"--scenario", "a.json", "--benchmark", "--ticks", "600"});
  REQUIRE(drawn.error.empty());
  CHECK(drawn.options.benchmark);
  CHECK_FALSE(drawn.options.headless);
  CHECK(drawn.options.warmup == 120); // the default
  const ParsedCommandLine headless = parse(
      {"--scenario", "a.json", "--benchmark", "--headless", "--warmup", "0"});
  REQUIRE(headless.error.empty());
  CHECK(headless.options.headless);
  CHECK(headless.options.warmup == 0);
  CHECK(parse({"--benchmark"}).error ==
        "--benchmark needs --scenario: what to measure");
  CHECK(parse({"--scenario", "a.json", "--benchmark", "--screenshot", "x.ppm"})
            .error == "--benchmark runs on its own (with --headless for the "
                      "simulation only)");
  CHECK(
      parse({"--scenario", "a.json", "--benchmark", "--warmup", "-1"}).error ==
      "--warmup needs a whole number of 0 or more");
}

TEST_CASE("--csv goes with --benchmark") {
  const ParsedCommandLine parsed =
      parse({"--scenario", "a.json", "--benchmark", "--csv", "out/bench.csv"});
  REQUIRE(parsed.error.empty());
  REQUIRE(parsed.options.csv);
  CHECK(parsed.options.csv->string() == "out/bench.csv");
  CHECK(parse({"--scenario", "a.json", "--headless", "--csv", "x.csv"}).error ==
        "--csv needs --benchmark: it holds a benchmark's frames");
  CHECK(parse({"--scenario", "a.json", "--benchmark", "--csv"}).error ==
        "--csv needs a file name");
}

TEST_CASE("--summary goes with --benchmark") {
  const ParsedCommandLine parsed =
      parse({"--scenario", "a.json", "--benchmark", "--summary", "s.csv"});
  REQUIRE(parsed.error.empty());
  REQUIRE(parsed.options.summary);
  CHECK(parsed.options.summary->string() == "s.csv");
  CHECK(parse({"--scenario", "a.json", "--headless", "--summary", "s.csv"})
            .error == "--summary needs --benchmark: it summarises a benchmark");
}

TEST_CASE("--sensor goes with --screenshot") {
  const ParsedCommandLine parsed = parse(
      {"--scenario", "a.json", "--screenshot", "w.ppm", "--sensor", "s.ppm"});
  REQUIRE(parsed.error.empty());
  REQUIRE(parsed.options.sensor);
  CHECK(parsed.options.sensor->string() == "s.ppm");
  CHECK(parse({"--scenario", "a.json", "--sensor", "s.ppm"}).error ==
        "--sensor goes with --screenshot: it saves the sensor's view of the "
        "same moment");
}

TEST_CASE("--depth goes with --sensor") {
  const ParsedCommandLine parsed =
      parse({"--scenario", "a.json", "--screenshot", "w.ppm", "--sensor",
             "s.png", "--depth", "d.pgm"});
  REQUIRE(parsed.error.empty());
  REQUIRE(parsed.options.depth);
  CHECK(parsed.options.depth->string() == "d.pgm");
  CHECK(parse({"--scenario", "a.json", "--screenshot", "w.ppm", "--depth",
               "d.pgm"})
            .error == "--depth goes with --sensor: it is the sensor's depth");
}

TEST_CASE("--ids goes with --sensor") {
  const ParsedCommandLine parsed =
      parse({"--scenario", "a.json", "--screenshot", "w.ppm", "--sensor",
             "s.png", "--ids", "i.pgm"});
  REQUIRE(parsed.error.empty());
  REQUIRE(parsed.options.ids);
  CHECK(
      parse({"--scenario", "a.json", "--screenshot", "w.ppm", "--ids", "i.pgm"})
          .error == "--ids goes with --sensor: it is the sensor's view");
}

TEST_CASE("--occupancy goes with --headless or --screenshot") {
  CHECK(parse({"--scenario", "a.json", "--headless", "--occupancy", "o.png"})
            .error.empty());
  CHECK(parse({"--scenario", "a.json", "--screenshot", "w.ppm", "--occupancy",
               "o.png"})
            .error.empty());
  CHECK(parse({"--scenario", "a.json", "--occupancy", "o.png"}).error ==
        "--occupancy goes with --headless or --screenshot: it saves the floor "
        "map at the end");
}

TEST_CASE("--heatmap goes with --headless or --screenshot") {
  CHECK(parse({"--scenario", "a.json", "--headless", "--heatmap", "h.png"})
            .error.empty());
  CHECK(parse({"--scenario", "a.json", "--heatmap", "h.png"}).error ==
        "--heatmap goes with --headless or --screenshot: it saves the run's "
        "contacts at the end");
}

TEST_CASE("--poses and --contacts go with --headless or --screenshot") {
  const ParsedCommandLine parsed =
      parse({"--scenario", "a.json", "--headless", "--poses", "p.json",
             "--contacts", "c.json"});
  REQUIRE(parsed.error.empty());
  CHECK(parsed.options.poses->string() == "p.json");
  CHECK(parsed.options.contacts->string() == "c.json");
  CHECK(parse({"--scenario", "a.json", "--poses", "p.json"}).error ==
        "--poses and --contacts go with --headless or --screenshot: they save "
        "the last frame");
}

TEST_CASE("--metadata goes with --headless or --screenshot") {
  CHECK(parse({"--scenario", "a.json", "--headless", "--metadata", "m.json"})
            .error.empty());
  CHECK(parse({"--scenario", "a.json", "--metadata", "m.json"}).error ==
        "--metadata goes with --headless or --screenshot: it describes the "
        "run's exports");
}

TEST_CASE("--export-frame: repeated, with an optional --output") {
  const ParsedCommandLine parsed =
      parse({"--scenario", "a.json", "--export-frame", "60", "--export-frame",
             "0", "--output", "out"});
  REQUIRE(parsed.error.empty());
  CHECK(parsed.options.exportFrames == std::vector<std::uint64_t>{60, 0});
  CHECK(parsed.options.outputRoot == std::filesystem::path("out"));
  CHECK(parse({"--replay", "r.json", "--export-frame", "5"}).error.empty());
  // The window never opens, so --headless does no harm.
  CHECK(parse({"--scenario", "a.json", "--headless", "--export-frame", "5"})
            .error.empty());
}

TEST_CASE("--export-frame runs on its own") {
  CHECK_FALSE(parse({"--export-frame", "5"}).error.empty()); // no scenario
  CHECK_FALSE(
      parse({"--scenario", "a.json", "--export-frame", "x"}).error.empty());
  CHECK_FALSE(
      parse({"--scenario", "a.json", "--export-frame", "-1"}).error.empty());
  CHECK_FALSE(parse({"--scenario", "a.json", "--output", "o"}).error.empty());
  CHECK_FALSE(parse({"--scenario", "a.json", "--export-frame", "5",
                     "--screenshot", "s.ppm"})
                  .error.empty());
  CHECK_FALSE(
      parse({"--scenario", "a.json", "--export-frame", "5", "--record", "r"})
          .error.empty());
  CHECK_FALSE(parse({"--scenario", "a.json", "--headless", "--export-frame",
                     "5", "--ticks", "9"})
                  .error.empty());
  CHECK_FALSE(parse({"--scenario", "a.json", "--headless", "--export-frame",
                     "5", "--poses", "p.json"})
                  .error.empty());
}

TEST_CASE("--sensor-view: a mode, for the window or a screenshot") {
  const ParsedCommandLine parsed =
      parse({"--sensor-view", "depth", "--panel", "--screenshot", "s.ppm"});
  REQUIRE(parsed.error.empty());
  CHECK(parsed.options.sensorView == rubblesim::SensorMode::Depth);
  CHECK(parse({"--sensor-view", "contacts"}).error.empty()); // the window
  CHECK_FALSE(parse({"--sensor-view", "rgb"}).error.empty());
  CHECK_FALSE(parse({"--sensor-view"}).error.empty());
  CHECK_FALSE(parse({"--sensor-view", "ids", "--headless", "--ticks", "5"})
                  .error.empty());
}

TEST_CASE("--check-export runs on its own") {
  const ParsedCommandLine parsed = parse({"--check-export", "out/s"});
  REQUIRE(parsed.error.empty());
  CHECK(parsed.options.checkExport == std::filesystem::path("out/s"));
  CHECK_FALSE(parse({"--check-export"}).error.empty());
  CHECK_FALSE(parse({"--check-export", "o", "--headless"}).error.empty());
}

TEST_CASE("--show debug turns the everyday set on in one go") {
  const ParsedCommandLine parsed = parse({"--show", "debug", "--hide", "axes"});
  REQUIRE(parsed.error.empty());
  REQUIRE(parsed.options.overlayChanges.size() == 8);
  CHECK(parsed.options.overlayChanges.front() ==
        std::pair{rubblesim::Overlay::Bounds, true});
  CHECK(parsed.options.overlayChanges.back() ==
        std::pair{rubblesim::Overlay::Axes, false});
}

TEST_CASE("--expand-panel, for the window or a screenshot") {
  CHECK(parse({"--expand-panel"}).options.expandPanel);
  CHECK(parse({"--expand-panel", "--panel", "--screenshot", "s.ppm"})
            .error.empty());
}

TEST_CASE("--video: a picture sequence, on its own (P10.3)") {
  const ParsedCommandLine good =
      parse({"--replay", "r.json", "--video", "frames", "--fps", "24",
             "--panel", "--view", "10", "30", "6", "--show", "contacts"});
  CHECK(good.error.empty());
  CHECK(good.options.video == std::filesystem::path("frames"));
  CHECK(good.options.fps == 24);
  CHECK(parse({"--video", "f", "--ticks", "60"}).error.empty());
  CHECK(parse({"--scenario", "s.json", "--video", "f"}).error.empty());
  CHECK(parse({"--video", "f"}).error ==
        "--video needs --ticks N for the demo scene: how long");
  CHECK(parse({"--video"}).error == "--video needs a folder name");
  CHECK(parse({"--fps", "30"}).error ==
        "--fps goes with --video: pictures per second");
  CHECK(parse({"--video", "f", "--ticks", "6", "--fps", "0"}).error ==
        "--fps needs a whole number of 1 or more");
  for (const char *other : {"--headless", "--record"}) {
    CAPTURE(other);
    std::vector<std::string_view> args = {"--video", "f", "--ticks", "6",
                                          other};
    if (std::string_view(other) == "--record") {
      args.push_back("r.json");
    }
    CHECK(rubblesim::parseCommandLine(args).error ==
          "--video runs on its own: it draws every "
          "picture offscreen from the start to the end");
  }
  CHECK(parse({"--video", "f", "--ticks", "6", "--poses", "p.json"}).error ==
        "--video saves pictures only: leave out the single-file options");
}

TEST_CASE("--camera starts at a named preset (P10.4)") {
  CHECK(parse({"--camera", "top"}).options.camera == "top");
  CHECK(parse({"--camera"}).error == "--camera needs a preset's name");
  CHECK(parse({"--camera", "top", "--screenshot", "s.ppm", "--view", "1", "2",
               "3"})
            .error == "--camera and --view both set the camera: use one");
}

TEST_CASE("--panel-sections names the sections that start open (P10.4)") {
  CHECK(parse({"--panel-sections", "timing,floor"}).options.panelSections ==
        std::vector<std::string>{"timing", "floor"});
  CHECK(parse({"--panel-sections", "none"}).options.panelSections ==
        std::vector<std::string>{});
  CHECK(parse({"--panel-sections", "timing,clock"}).error ==
        "--panel-sections: no section \"clock\"; the sections are replay, "
        "contacts, floor, timing, metrics, overlays and keys (or none)");
}
