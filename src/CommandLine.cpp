#include "rubblesim/CommandLine.h"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <iterator>

namespace rubblesim {

namespace {

// Whole-string conversions: "12abc" and "" are errors, not 12 and 0.
template <typename Integer>
std::optional<Integer> toInteger(std::string_view text) {
  Integer value{};
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

std::optional<float> toFloat(std::string_view text) {
  // std::from_chars for floats is missing from some standard libraries
  // (older libc++), so use strtof on a copy that ends in '\0'.
  const std::string copy(text);
  char *end = nullptr;
  const float value = std::strtof(copy.c_str(), &end);
  if (copy.empty() || end != copy.c_str() + copy.size()) {
    return std::nullopt;
  }
  return value;
}

} // namespace

std::string usageText() {
  return "usage: rubblesim [options]\n"
         "\n"
         "  --scenario FILE      load a scenario (default: the demo scene)\n"
         "  --seed N             use this seed instead of the scenario's\n"
         "  --headless           run without a window; needs --ticks, unless\n"
         "                       the scenario has \"run_seconds\"\n"
         "  --check-determinism  run twice for --ticks ticks and report the\n"
         "                       first tick and object that differ\n"
         "  --ticks N            how many ticks to run (headless), or to run\n"
         "                       before a screenshot\n"
         "  --screenshot FILE    draw one frame offscreen to FILE (.ppm)\n"
         "  --record FILE        save the run (setup and every tick's\n"
         "                       command) to FILE when it ends (.json)\n"
         "  --replay FILE        play a recording (with the window,\n"
         "                       --headless or --screenshot)\n"
         "  --seek TICK          after --ticks, jump the replay to TICK\n"
         "                       (headless or screenshot); repeat to jump\n"
         "                       several times, in order\n"
         "  --view YAW PITCH D   screenshot camera: degrees, degrees, metres\n"
         "  --panel              draw the control panel in the screenshot\n"
         "  --expand-panel       open every panel section at full size\n"
         "  --benchmark          time a scenario's run, drawn offscreen (with\n"
         "                       --headless: the simulation only); --ticks N\n"
         "                       or its run_seconds\n"
         "  --csv FILE           with --benchmark: write every measured frame\n"
         "                       as a CSV row\n"
         "  --sensor FILE        with --screenshot: also save the sensor\n"
         "                       camera's view (PPM)\n"
         "  --depth FILE         with --sensor: also save its depth in\n"
         "                       millimetres (16-bit PGM) and a preview PNG\n"
         "  --ids FILE           with --sensor: also save which object each\n"
         "                       pixel shows (16-bit PGM) and a preview PNG\n"
         "  --occupancy FILE     with --headless or --screenshot: save the\n"
         "                       floor map as a PNG, one pixel per cell\n"
         "  --heatmap FILE       with --headless or --screenshot: save where\n"
         "                       the contacts pushed over the run (PNG)\n"
         "  --poses FILE         with --headless or --screenshot: every\n"
         "                       object's pose in the last frame (JSON)\n"
         "  --contacts FILE      likewise, the last frame's contacts (JSON)\n"
         "  --metadata FILE      with --headless or --screenshot: describe\n"
         "                       the run and list its exports (JSON)\n"
         "  --export-frame N     save every output of tick N into\n"
         "                       output/scenario_NNNN/ (the scope's layout,\n"
         "                       with metadata, replay and timings); repeat\n"
         "                       for more frames; needs --scenario or\n"
         "                       --replay\n"
         "  --check-export DIR   check an export folder: every file there,\n"
         "                       readable and consistent (no window)\n"
         "  --output DIR         with --export-frame: the folder to export\n"
         "                       into (default: output)\n"
         "  --summary FILE       with --benchmark: write the summary as a\n"
         "                       one-row CSV\n"
         "  --warmup N           ticks to run and drop before measuring\n"
         "                       (default 120)\n"
         "  --pixel ROWS         the pixel look: draw ROWS rows tall, scaled\n"
         "                       up (0 turns it off)\n"
         "  --video DIR          draw the run offscreen into DIR as a picture\n"
         "                       sequence (frame_00000.png, ...) for a video;\n"
         "                       --ticks N, or the replay's or scenario's\n"
         "                       length; with --view, --panel, --show\n"
         "  --panel-sections L   the panel sections open at the start, e.g.\n"
         "                       timing,floor (replay, contacts, floor,\n"
         "                       timing, metrics, overlays, keys; or none)\n"
         "  --camera NAME        start at the scene's camera preset NAME\n"
         "                       (its panel buttons: overview, top, ...)\n"
         "  --fps N              with --video: pictures per second of\n"
         "                       simulated time (default 30)\n"
         "  --sensor-view MODE   show the sensor's frustum and its live view\n"
         "                       (camera, depth, ids or contacts); in a\n"
         "                       screenshot with --panel\n"
         "  --show NAME          turn a debug overlay on (bounds, contacts,\n"
         "                       graph, velocity, trails, grid, labels, axes,\n"
         "                       occupancy, sensor; all start off), or debug\n"
         "                       for bounds to axes at once\n"
         "  --hide NAME          turn one off\n"
         "  -h, --help           show this help\n"
         "\n"
         "With no options, opens a window on the demo scene.\n";
}

ParsedCommandLine parseCommandLine(std::span<const std::string_view> args) {
  ParsedCommandLine result;
  Options &options = result.options;
  const auto failWith = [&result](std::string message) {
    result.error = std::move(message);
    return result;
  };

  for (std::size_t i = 0; i < args.size(); ++i) {
    const std::string_view arg = args[i];
    // The value after an option, if there is one.
    const auto value =
        [&](std::size_t offset) -> std::optional<std::string_view> {
      if (i + offset >= args.size()) {
        return std::nullopt;
      }
      return args[i + offset];
    };

    if (arg == "-h" || arg == "--help") {
      options.help = true;
    } else if (arg == "--headless") {
      options.headless = true;
    } else if (arg == "--check-determinism") {
      options.checkDeterminism = true;
    } else if (arg == "--panel") {
      options.panel = true;
    } else if (arg == "--expand-panel") {
      options.expandPanel = true;
    } else if (arg == "--scenario" || arg == "--screenshot" ||
               arg == "--record" || arg == "--replay") {
      const auto file = value(1);
      if (!file || file->starts_with("--")) {
        return failWith(std::string(arg) + " needs a file name");
      }
      (arg == "--scenario"     ? options.scenario
       : arg == "--screenshot" ? options.screenshot
       : arg == "--record"     ? options.record
                               : options.replay) = std::filesystem::path(*file);
      ++i;
    } else if (arg == "--seed") {
      const auto text = value(1);
      const auto seed = text ? toInteger<std::uint64_t>(*text) : std::nullopt;
      if (!seed) {
        return failWith("--seed needs a whole number of 0 or more");
      }
      options.seed = *seed;
      ++i;
    } else if (arg == "--metadata") {
      const auto path = value(1);
      if (!path) {
        return failWith("--metadata needs a file name");
      }
      options.metadata = std::filesystem::path(*path);
      ++i;
    } else if (arg == "--poses" || arg == "--contacts") {
      const auto path = value(1);
      if (!path) {
        return failWith(std::string(arg) + " needs a file name");
      }
      (arg == "--poses" ? options.poses : options.contacts) =
          std::filesystem::path(*path);
      ++i;
    } else if (arg == "--heatmap") {
      const auto path = value(1);
      if (!path) {
        return failWith("--heatmap needs a file name");
      }
      options.heatmap = std::filesystem::path(*path);
      ++i;
    } else if (arg == "--occupancy") {
      const auto path = value(1);
      if (!path) {
        return failWith("--occupancy needs a file name");
      }
      options.occupancy = std::filesystem::path(*path);
      ++i;
    } else if (arg == "--ids") {
      const auto path = value(1);
      if (!path) {
        return failWith("--ids needs a file name");
      }
      options.ids = std::filesystem::path(*path);
      ++i;
    } else if (arg == "--depth") {
      const auto path = value(1);
      if (!path) {
        return failWith("--depth needs a file name");
      }
      options.depth = std::filesystem::path(*path);
      ++i;
    } else if (arg == "--sensor") {
      const auto path = value(1);
      if (!path) {
        return failWith("--sensor needs a file name");
      }
      options.sensor = std::filesystem::path(*path);
      ++i;
    } else if (arg == "--summary") {
      const auto path = value(1);
      if (!path) {
        return failWith("--summary needs a file name");
      }
      options.summary = std::filesystem::path(*path);
      ++i;
    } else if (arg == "--csv") {
      const auto path = value(1);
      if (!path) {
        return failWith("--csv needs a file name");
      }
      options.csv = std::filesystem::path(*path);
      ++i;
    } else if (arg == "--benchmark") {
      options.benchmark = true;
    } else if (arg == "--warmup") {
      const auto text = value(1);
      const auto ticks = text ? toInteger<std::int64_t>(*text) : std::nullopt;
      if (!ticks || *ticks < 0) {
        return failWith("--warmup needs a whole number of 0 or more");
      }
      options.warmup = *ticks;
      ++i;
    } else if (arg == "--pixel") {
      const auto text = value(1);
      const auto rows = text ? toInteger<int>(*text) : std::nullopt;
      if (!rows || *rows < 0) {
        return failWith("--pixel needs a number of rows, 0 or more");
      }
      options.pixelHeight = *rows;
      ++i;
    } else if (arg == "--export-frame") {
      const auto text = value(1);
      const auto tick = text ? toInteger<std::uint64_t>(*text) : std::nullopt;
      if (!tick) {
        return failWith(
            "--export-frame needs a tick: a whole number of 0 or more");
      }
      options.exportFrames.push_back(*tick);
      ++i;
    } else if (arg == "--sensor-view") {
      const auto name = value(1);
      const auto mode = name ? sensorModeNamed(*name) : std::nullopt;
      if (!mode) {
        return failWith(
            "--sensor-view needs a view: camera, depth, ids or contacts");
      }
      options.sensorView = *mode;
      ++i;
    } else if (arg == "--check-export") {
      const auto path = value(1);
      if (!path) {
        return failWith("--check-export needs a folder name");
      }
      options.checkExport = std::filesystem::path(*path);
      ++i;
    } else if (arg == "--video") {
      const auto path = value(1);
      if (!path) {
        return failWith("--video needs a folder name");
      }
      options.video = std::filesystem::path(*path);
      ++i;
    } else if (arg == "--panel-sections") {
      const auto list = value(1);
      if (!list) {
        return failWith("--panel-sections needs a list, such as timing,floor");
      }
      constexpr std::string_view kSections[] = {
          "replay",  "contacts", "floor", "timing",
          "metrics", "overlays", "keys"};
      std::vector<std::string> sections;
      std::string_view rest = *list;
      while (!rest.empty() && rest != "none") {
        const std::size_t comma = rest.find(',');
        const std::string_view name = rest.substr(0, comma);
        if (std::find(std::begin(kSections), std::end(kSections), name) ==
            std::end(kSections)) {
          return failWith("--panel-sections: no section \"" +
                          std::string(name) +
                          "\"; the sections are replay, contacts, floor, "
                          "timing, metrics, overlays and keys (or none)");
        }
        sections.emplace_back(name);
        rest = comma == std::string_view::npos ? std::string_view{}
                                               : rest.substr(comma + 1);
      }
      options.panelSections = sections;
      ++i;
    } else if (arg == "--camera") {
      const auto name = value(1);
      if (!name) {
        return failWith("--camera needs a preset's name");
      }
      options.camera = std::string(*name);
      ++i;
    } else if (arg == "--fps") {
      const auto text = value(1);
      const auto fps = text ? toInteger<int>(*text) : std::nullopt;
      if (!fps || *fps < 1) {
        return failWith("--fps needs a whole number of 1 or more");
      }
      options.fps = *fps;
      ++i;
    } else if (arg == "--output") {
      const auto path = value(1);
      if (!path) {
        return failWith("--output needs a folder name");
      }
      options.outputRoot = std::filesystem::path(*path);
      ++i;
    } else if (arg == "--seek") {
      const auto text = value(1);
      const auto tick = text ? toInteger<std::uint64_t>(*text) : std::nullopt;
      if (!tick) {
        return failWith("--seek needs a tick: a whole number of 0 or more");
      }
      options.seeks.push_back(*tick);
      ++i;
    } else if (arg == "--ticks") {
      const auto text = value(1);
      const auto ticks = text ? toInteger<std::int64_t>(*text) : std::nullopt;
      if (!ticks || *ticks < 0) {
        return failWith("--ticks needs a whole number of 0 or more");
      }
      options.ticks = *ticks;
      ++i;
    } else if (arg == "--show" || arg == "--hide") {
      const auto name = value(1);
      if (name == "debug") { // the everyday set, all at once (P10.1)
        for (const Overlay overlay : debugOverlays()) {
          options.overlayChanges.emplace_back(overlay, arg == "--show");
        }
        ++i;
        continue;
      }
      const auto overlay = name ? overlayNamed(*name) : std::nullopt;
      if (!overlay) {
        std::string names;
        for (const OverlayInfo &info : overlayList()) {
          names += (names.empty() ? "" : ", ") + std::string(info.name);
        }
        return failWith(std::string(arg) + " needs an overlay: " + names +
                        ", or debug for the everyday set");
      }
      options.overlayChanges.emplace_back(*overlay, arg == "--show");
      ++i;
    } else if (arg == "--view") {
      glm::vec3 view{};
      for (int part = 0; part < 3; ++part) {
        const auto text = value(1 + static_cast<std::size_t>(part));
        const auto number = text ? toFloat(*text) : std::nullopt;
        if (!number) {
          return failWith("--view needs three numbers: yaw pitch distance");
        }
        view[part] = *number;
      }
      options.view = view;
      i += 3;
    } else {
      return failWith("unknown option '" + std::string(arg) + "'");
    }
  }

  // Combinations that can't be right.
  if (options.sensorView &&
      (options.headless || options.benchmark || options.checkDeterminism ||
       !options.exportFrames.empty())) {
    return failWith("--sensor-view is for the window or a screenshot");
  }
  if (options.checkExport && args.size() != 2) {
    return failWith("--check-export runs on its own");
  }
  if (options.outputRoot && options.exportFrames.empty()) {
    return failWith("--output goes with --export-frame: where to export");
  }
  if (!options.exportFrames.empty()) { // P9.9: a mode of its own
    if (!options.scenario && !options.replay) {
      return failWith("--export-frame needs --scenario or --replay: the demo "
                      "scene has no sensor or floor map");
    }
    if (options.screenshot || options.benchmark || options.checkDeterminism ||
        options.record || !options.seeks.empty() || options.ticks) {
      return failWith("--export-frame runs on its own: it runs to its last "
                      "frame and saves its own replay and timings");
    }
    if (options.sensor || options.depth || options.ids || options.occupancy ||
        options.heatmap || options.poses || options.contacts ||
        options.metadata || options.csv || options.summary) {
      return failWith("--export-frame writes every output itself: leave out "
                      "the single-file options");
    }
  }
  if (options.camera && options.view) {
    return failWith("--camera and --view both set the camera: use one");
  }
  if (options.fps && !options.video) {
    return failWith("--fps goes with --video: pictures per second");
  }
  if (options.video) { // P10.3: a mode of its own
    if (options.headless || options.screenshot || options.benchmark ||
        options.checkDeterminism || !options.exportFrames.empty() ||
        options.record || !options.seeks.empty()) {
      return failWith("--video runs on its own: it draws every picture "
                      "offscreen from the start to the end");
    }
    if (options.sensor || options.depth || options.ids || options.occupancy ||
        options.heatmap || options.poses || options.contacts ||
        options.metadata || options.csv || options.summary) {
      return failWith("--video saves pictures only: leave out the "
                      "single-file options");
    }
    if (!options.scenario && !options.replay && !options.ticks) {
      return failWith("--video needs --ticks N for the demo scene: how long");
    }
  }
  if (options.record && (options.screenshot || options.checkDeterminism)) {
    return failWith("--record works with a window or --headless only");
  }
  if (options.checkDeterminism && !options.ticks) {
    return failWith("--check-determinism needs --ticks N: how long to run");
  }
  if (options.checkDeterminism && (options.headless || options.screenshot)) {
    return failWith(
        "--check-determinism can't be used with --headless or --screenshot");
  }
  if (!options.seeks.empty() &&
      (!options.replay || !(options.headless || options.screenshot))) {
    return failWith("--seek needs --replay, and --headless or --screenshot");
  }
  if (options.replay && (options.scenario || options.seed)) {
    return failWith("--replay brings its own scenario and seed: leave out "
                    "--scenario and --seed");
  }
  if (options.headless && !options.ticks && !options.replay &&
      !options.scenario) {
    return failWith("--headless needs --ticks N: how long to run");
  }
  if (options.csv && !options.benchmark) {
    return failWith("--csv needs --benchmark: it holds a benchmark's frames");
  }
  if (options.metadata && !options.headless && !options.screenshot) {
    return failWith("--metadata goes with --headless or --screenshot: it "
                    "describes the run's exports");
  }
  if ((options.poses || options.contacts) && !options.headless &&
      !options.screenshot) {
    return failWith("--poses and --contacts go with --headless or "
                    "--screenshot: they save the last frame");
  }
  if (options.heatmap && !options.headless && !options.screenshot) {
    return failWith("--heatmap goes with --headless or --screenshot: it "
                    "saves the run's contacts at the end");
  }
  if (options.occupancy && !options.headless && !options.screenshot) {
    return failWith("--occupancy goes with --headless or --screenshot: it "
                    "saves the floor map at the end");
  }
  if (options.ids && !options.sensor) {
    return failWith("--ids goes with --sensor: it is the sensor's view");
  }
  if (options.depth && !options.sensor) {
    return failWith("--depth goes with --sensor: it is the sensor's depth");
  }
  if (options.sensor && !options.screenshot) {
    return failWith("--sensor goes with --screenshot: it saves the sensor's "
                    "view of the same moment");
  }
  if (options.summary && !options.benchmark) {
    return failWith("--summary needs --benchmark: it summarises a benchmark");
  }
  if (options.benchmark && !options.scenario) {
    return failWith("--benchmark needs --scenario: what to measure");
  }
  if (options.benchmark && (options.screenshot || options.replay ||
                            options.record || options.checkDeterminism)) {
    return failWith("--benchmark runs on its own (with --headless for the "
                    "simulation only)");
  }
  if (options.headless && options.screenshot) {
    return failWith("--headless and --screenshot can't be used together");
  }
  if (options.ticks && !options.headless && !options.screenshot &&
      !options.checkDeterminism && !options.benchmark && !options.video) {
    return failWith("--ticks needs --headless, --screenshot, --video, "
                    "--check-determinism or --benchmark");
  }
  if (options.seed && !options.scenario) {
    return failWith("--seed needs --scenario: the demo scene has no seed");
  }
  if ((options.view || options.panel) && !options.screenshot &&
      !options.video) {
    return failWith("--view and --panel only apply to --screenshot or "
                    "--video");
  }
  return result;
}

} // namespace rubblesim
