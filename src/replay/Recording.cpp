#include "rubblesim/replay/Recording.h"

#include "rubblesim/Version.h"
#include "rubblesim/replay/StateHash.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace rubblesim {

using nlohmann::json;

void Recording::addCommand(const InputCommand &command) {
  if (!commands.empty() && commands.back().command == command) {
    ++commands.back().ticks;
  } else {
    commands.push_back({command, 1});
  }
}

void Recording::addCheckpoint(const World &world, bool last) {
  const std::uint64_t tick = world.tick();
  const bool due = checkEvery != 0 && tick % checkEvery == 0;
  if (tick == 0 || (!due && !last) ||
      (!checkpoints.empty() && checkpoints.back().tick == tick)) {
    return;
  }
  checkpoints.push_back({tick, hashState(world.state())});
}

std::uint64_t Recording::tickCount() const {
  std::uint64_t total = 0;
  for (const CommandRun &run : commands) {
    total += run.ticks;
  }
  return total;
}

std::string_view buildKind() {
  // NDEBUG is defined by optimised (Release) builds: it switches off assert.
#ifdef NDEBUG
  return "optimised";
#else
  return "debug";
#endif
}

Recording beginRecording(const World &world,
                         std::optional<std::string> scenarioJson,
                         std::uint64_t seed,
                         std::optional<std::string> catalogueJson) {
  Recording recording;
  recording.program = "RubbleSim " + std::string(versionString());
  recording.build = std::string(buildKind());
  recording.scenarioJson = std::move(scenarioJson);
  recording.catalogueJson = std::move(catalogueJson);
  recording.seed = seed;
  recording.engine = world.engine();
  recording.timestepSeconds = world.timestepSeconds();
  recording.initialHash = hashState(world.state());
  for (const Object &object : world.objects()) {
    recording.initialObjects.push_back({object.id, object.transform.position,
                                        object.transform.rotation,
                                        object.velocity});
  }
  return recording;
}

namespace {

constexpr std::string_view kFormatName = "rubblesim-recording";

// A float goes into JSON as a double (exact: every float is a double), and
// nlohmann writes doubles with the fewest digits that read back to the same
// double, so reading it and converting to float gives back the same bits.
json vec(const glm::vec3 &v) { return json::array({v.x, v.y, v.z}); }
json quat(const glm::quat &q) { return json::array({q.w, q.x, q.y, q.z}); }

// Reading: every lookup goes through these, so a missing or wrong field
// names itself instead of throwing nlohmann's own message.
const json &field(const json &object, const char *name) {
  if (!object.is_object() || !object.contains(name)) {
    throw RecordingError(std::string("recording: missing \"") + name + "\"");
  }
  return object.at(name);
}

float number(const json &value, const char *what) {
  if (!value.is_number()) {
    throw RecordingError(std::string("recording: ") + what +
                         " must be a number");
  }
  return static_cast<float>(value.get<double>());
}

std::uint64_t whole(const json &value, const char *what) {
  if (!value.is_number_unsigned()) {
    throw RecordingError(std::string("recording: ") + what +
                         " must be a whole number of 0 or more");
  }
  return value.get<std::uint64_t>();
}

// A hash written as 16 hex digits.
std::uint64_t hashFrom(const json &value, const char *what) {
  const std::string text = value.is_string() ? value.get<std::string>() : "";
  const bool hex =
      text.size() == 16 && std::all_of(text.begin(), text.end(), [](char c) {
        return std::isxdigit(static_cast<unsigned char>(c)) != 0;
      });
  if (!hex) {
    throw RecordingError(std::string("recording: ") + what +
                         " must be 16 hex digits");
  }
  return std::stoull(text, nullptr, 16);
}

const json &array(const json &value, std::size_t size, const char *what) {
  if (!value.is_array() || (size != 0 && value.size() != size)) {
    throw RecordingError(std::string("recording: ") + what + " must be a list" +
                         (size != 0 ? " of " + std::to_string(size) : ""));
  }
  return value;
}

} // namespace

std::string recordingToJson(const Recording &recording) {
  // Written by hand, a field per line in a fixed order, with one object or
  // command per line: easy to read and diff. Each value is dumped by nlohmann,
  // which writes numbers exactly.
  const json scenario =
      recording.scenarioJson
          // Scenario files may hold // comments (P2.8):
          // the data is kept, the comments are not.
          ? json::parse(*recording.scenarioJson, nullptr, true, true)
          : json(nullptr);
  std::string out = "{\n";
  const auto line = [&out](std::string_view key, const json &value,
                           bool last = false) {
    out += " \"" + std::string(key) + "\": " + value.dump() +
           (last ? "\n" : ",\n");
  };
  // A list with one item per line.
  const auto list = [&out](std::string_view key, const json &items,
                           std::string_view indent, bool last) {
    out += std::string(indent) + "\"" + std::string(key) + "\": [";
    for (std::size_t i = 0; i < items.size(); ++i) {
      out += (i == 0 ? "\n" : ",\n") + std::string(indent) + "  " +
             items[i].dump();
    }
    out += (items.empty() ? "]" : "\n" + std::string(indent) + "]") +
           std::string(last ? "\n" : ",\n");
  };

  line("format", kFormatName);
  line("version", Recording::kFormatVersion);
  line("program", recording.program);
  line("build", recording.build);
  line("scenario", scenario);
  line("catalogue",
       recording.catalogueJson
           ? json::parse(*recording.catalogueJson, nullptr, true, true)
           : json(nullptr));
  line("seed", recording.seed);
  line("physics", std::string(engineName(recording.engine)));
  line("timestep", recording.timestepSeconds);
  line("ticks", recording.tickCount());

  json objects = json::array();
  for (const InitialObject &object : recording.initialObjects) {
    json entry = json::object();
    entry["id"] = object.id;
    entry["position"] = vec(object.position);
    entry["rotation"] = quat(object.rotation);
    entry["velocity"] = vec(object.velocity);
    objects.push_back(entry);
  }
  out += " \"initial\": {\n  \"hash\": \"" + hashText(recording.initialHash) +
         "\",\n";
  list("objects", objects, "  ", true);
  out += " },\n";

  // [x, z, ticks]: drive across, drive forwards, for this many ticks.
  json commands = json::array();
  for (const CommandRun &run : recording.commands) {
    commands.push_back(json::array(
        {run.command.pusherMove.x, run.command.pusherMove.y, run.ticks}));
  }
  list("commands", commands, " ", false);

  // [tick, hash]: the state hash after that tick.
  line("check_every", recording.checkEvery);
  json checks = json::array();
  for (const Checkpoint &checkpoint : recording.checkpoints) {
    checks.push_back(json::array({checkpoint.tick, hashText(checkpoint.hash)}));
  }
  list("checks", checks, " ", true);
  out += "}\n";
  return out;
}

namespace {

Recording parseRecording(const json &in);

} // namespace

Recording recordingFromJson(std::string_view text) {
  json in;
  try {
    in = json::parse(text);
  } catch (const json::parse_error &error) {
    throw RecordingError(std::string("recording: not valid JSON: ") +
                         error.what());
  }
  try {
    return parseRecording(in);
  } catch (const json::exception &error) {
    // A field of the wrong type (a number where text should be...).
    throw RecordingError(std::string("recording: ") + error.what());
  }
}

namespace {

Recording parseRecording(const json &in) {
  if (!in.is_object() || in.value("format", "") != kFormatName) {
    throw RecordingError("recording: not a RubbleSim recording (\"format\" "
                         "should be \"rubblesim-recording\")");
  }
  const std::uint64_t version = whole(field(in, "version"), "version");
  if (version < Recording::kOldestReadableVersion ||
      version > Recording::kFormatVersion) {
    throw RecordingError("recording: format version " +
                         std::to_string(version) +
                         ", this program reads versions " +
                         std::to_string(Recording::kOldestReadableVersion) +
                         " to " + std::to_string(Recording::kFormatVersion));
  }

  Recording recording;
  recording.program = field(in, "program").get<std::string>();
  recording.build = field(in, "build").get<std::string>();
  const json &scenario = field(in, "scenario");
  if (!scenario.is_null()) {
    recording.scenarioJson = scenario.dump();
  }
  if (version >= 3) {
    const json &catalogue = field(in, "catalogue");
    if (!catalogue.is_null()) {
      recording.catalogueJson = catalogue.dump();
    }
  }
  recording.seed = whole(field(in, "seed"), "seed");
  const std::string engine = field(in, "physics").get<std::string>();
  if (engine != "box" && engine != "mujoco") {
    throw RecordingError("recording: physics must be \"box\" or \"mujoco\"");
  }
  recording.engine =
      engine == "box" ? PhysicsEngine::Box : PhysicsEngine::Mujoco;
  recording.timestepSeconds = number(field(in, "timestep"), "timestep");

  const json &initial = field(in, "initial");
  recording.initialHash = hashFrom(field(initial, "hash"), "initial hash");
  for (const json &object :
       array(field(initial, "objects"), 0, "initial objects")) {
    InitialObject start;
    start.id = static_cast<std::uint32_t>(whole(field(object, "id"), "id"));
    const json &p = array(field(object, "position"), 3, "position");
    const json &r = array(field(object, "rotation"), 4, "rotation");
    const json &v = array(field(object, "velocity"), 3, "velocity");
    start.position = {number(p[0], "position"), number(p[1], "position"),
                      number(p[2], "position")};
    start.rotation = {number(r[0], "rotation"), number(r[1], "rotation"),
                      number(r[2], "rotation"), number(r[3], "rotation")};
    start.velocity = {number(v[0], "velocity"), number(v[1], "velocity"),
                      number(v[2], "velocity")};
    recording.initialObjects.push_back(start);
  }

  for (const json &run : array(field(in, "commands"), 0, "commands")) {
    const json &parts = array(run, 3, "each command");
    CommandRun command;
    command.command.pusherMove = {number(parts[0], "command"),
                                  number(parts[1], "command")};
    command.ticks = whole(parts[2], "a command's ticks");
    recording.commands.push_back(command);
  }
  if (recording.tickCount() != whole(field(in, "ticks"), "ticks")) {
    throw RecordingError("recording: \"ticks\" doesn't match the commands");
  }

  if (version < 2) {
    recording.checkEvery = 0; // made before checkpoints existed
    return recording;
  }
  recording.checkEvery = whole(field(in, "check_every"), "check_every");
  for (const json &check : array(field(in, "checks"), 0, "checks")) {
    const json &parts = array(check, 2, "each check");
    const Checkpoint checkpoint{whole(parts[0], "a check's tick"),
                                hashFrom(parts[1], "a check's hash")};
    if (checkpoint.tick == 0 || checkpoint.tick > recording.tickCount() ||
        (!recording.checkpoints.empty() &&
         checkpoint.tick <= recording.checkpoints.back().tick)) {
      throw RecordingError("recording: checks must be in tick order, within "
                           "the recorded ticks");
    }
    recording.checkpoints.push_back(checkpoint);
  }
  return recording;
}

} // namespace

void saveRecording(const Recording &recording,
                   const std::filesystem::path &path) {
  std::ofstream file(path, std::ios::binary);
  file << recordingToJson(recording);
  if (!file) {
    throw RecordingError("can't write " + path.string());
  }
}

Recording loadRecording(const std::filesystem::path &path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    throw RecordingError("can't read " + path.string());
  }
  std::ostringstream text;
  text << file.rdbuf();
  try {
    return recordingFromJson(text.str());
  } catch (const RecordingError &error) {
    throw RecordingError(path.string() + ": " + error.what());
  }
}

} // namespace rubblesim
