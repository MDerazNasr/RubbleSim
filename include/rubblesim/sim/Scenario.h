#pragma once

#include "rubblesim/physics/PhysicsEngine.h"
#include "rubblesim/sim/Shape.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace rubblesim {

// Everything needed to set up one run, as read from a scenario file (JSON).
// Units are metres, kilograms, seconds and, in the file, degrees.
// See configs/blocked_doorway.json for an example of every setting.

// The arena's four walls, by the way they face from the middle: north is
// towards -z (away from the default camera), south +z, west -x, east +x.
enum class Wall { North, South, West, East };

// A picture hung on a wall's inside (P7.6): a window, a door, a painting.
// Drawing only: it doesn't touch the physics.
struct WallPicture {
  std::string texture;
  Wall wall = Wall::North;
  float along = 0.0F;  // its centre along the wall from the wall's middle
  float height = 1.0F; // its centre above the floor
  glm::vec2 size{1.0F, 1.0F}; // width and height, metres
};

// A piece of furniture standing against a wall's inside, facing into the
// room (P7.6): a static box with its texture's front cell towards the room.
struct FurnitureSpec {
  std::string texture;
  Wall wall = Wall::North;
  float along = 0.0F;
  glm::vec3 size{1.0F, 1.0F, 0.5F}; // width, height, depth (out from the wall)
};

// How the arena looks (P7.6): textured floor and walls, pictures, a rug,
// furniture; and one wall cut down so the camera sees in ("cutaway").
struct RoomSpec {
  std::string floorTexture; // repeats every tileMetres
  std::string wallTexture;
  float tileMetres = 1.0F;
  std::optional<Wall> cutaway;
  float cutawayHeight = 0.3F;
  std::vector<WallPicture> pictures;
  std::vector<FurnitureSpec> furniture;
  // A rug lying on the floor (drawing only): its texture, centre (x, z) and
  // size (x, z).
  std::string rugTexture;
  glm::vec2 rugCentre{0.0F, 0.0F};
  glm::vec2 rugSize{2.0F, 1.5F};
};

struct ArenaSpec {
  float width = 10.0F; // inside the walls, along x
  float depth = 10.0F; // inside the walls, along z
  float wallHeight = 1.0F;
  float wallThickness = 0.2F;
};

// A stretch of floor the robot must clear (P7.11), a rectangle in x and z:
// the scenario reports how much of it is free of rubble.
struct PathSpec {
  std::string name = "path";
  glm::vec2 min{0.0F, 0.0F};
  glm::vec2 max{0.0F, 0.0F};
};

// One step of a scenario's drive (P7.11): from `seconds` after the start,
// move the robot this way (x, z, each -1 to 1) until the next step.
struct DriveStep {
  float seconds = 0.0F;
  glm::vec2 move{0.0F, 0.0F};
};

struct PusherSpec {
  glm::vec2 position{0.0F, 3.5F}; // x and z on the floor
  float width = 1.4F;
  float height = 0.5F;
  float thickness = 0.15F;
  float maxSpeed = 2.0F; // metres per second
  // Draw the robot (P7.7) behind the blade, and the blade in its steel and
  // hazard stripes; otherwise the blade is a plain yellow box.
  bool robot = false;
};

// One kind of everyday object (P7.4): its shape, real size and mass, how it
// grips, rolls and bounces, and its picture. Listed in configs/objects.json.
struct ObjectKind {
  std::string name;  // what scenarios call it: "soccer_ball"
  std::string label; // what people call it: "Soccer ball"
  Shape shape = Shape::Box;
  glm::vec3 size{1.0F, 1.0F, 1.0F}; // full extent, metres, standing upright
  float mass = 1.0F;                // kilograms
  float friction = 0.5F;
  float rollingFriction = 0.001F; // metres
  float restitution = 0.1F;
  std::string texture; // under assets/
  // Colours it comes in (a tint for its texture); empty: its own colours.
  std::vector<glm::vec3> colours;
};

// Every kind there is (P7.4), in the order the file lists them.
struct ObjectCatalogue {
  std::vector<ObjectKind> kinds;
  // The file's text, as read: recordings carry it (P7.5) so a replay uses
  // the same kinds even after the file changes.
  std::string sourceJson;
  // The kind with this name, or nullptr.
  const ObjectKind *find(std::string_view name) const;
};

struct ObjectSpec {
  // The catalogue kind it was made from ("barrel"), or empty (P7.4).
  std::string kind;
  Shape shape = Shape::Box;
  glm::vec3 position{0.0F, 0.0F, 0.0F};
  glm::vec3 rotationRadians{0.0F, 0.0F, 0.0F};
  glm::vec3 size{1.0F, 1.0F, 1.0F}; // full extent along each axis
  // Either a mass (kg) or a density (kg per cubic metre), never both; the
  // scene builder works out the mass from a density and the shape's volume.
  float mass = 1.0F;
  std::optional<float> density;
  float friction = 0.5F;
  float rollingFriction = 0.001F; // metres; see Object
  float restitution = 0.1F;
  bool isStatic = false;
  std::optional<glm::vec3> color; // a default per shape if not given
  // The picture on its surface (P7.2): "checker", or a PNG under assets/.
  // Textured objects are drawn untinted (white) unless a colour is given.
  std::string texture;
};

// "Put `count` objects of this kind somewhere in this area": the seed decides
// where (P2.9).
struct GenerationRule {
  std::string kind; // box, plank, pipe, rubble, crate or barrier
  int count = 0;
  glm::vec2 areaMin{0.0F, 0.0F}; // x and z
  glm::vec2 areaMax{0.0F, 0.0F};
  // A picture for every object it makes (P10.1), lightly tinted by each
  // one's own colour. Looks only: the objects, and the seed's draws, are
  // the same with or without it.
  std::string texture;
};

struct CameraSpec {
  std::string name;
  glm::vec3 target{0.0F, 0.5F, 0.0F};
  float yawRadians = 0.0F;
  float pitchRadians = 0.5F;
  float distance = 10.0F;
};

// The sensor camera (P9.1): a fixed viewpoint and image size for exported
// frames, whatever the window shows. Like a robot's mounted camera: it
// doesn't move with the user's view.
struct SensorSpec {
  glm::vec3 position{0.0F, 6.0F, 7.0F};
  glm::vec3 lookAt{0.0F, 0.0F, 0.0F};
  float verticalFovDegrees = 60.0F;
  float nearMetres = 0.1F; // nothing closer is seen
  float farMetres = 30.0F; // nor further: also the depth image's range
  int width = 640;         // pixels
  int height = 480;
};

// "Put a random mix of everyday objects here" (P7.5): how many, where, and
// which kinds, drawn from the scene's seed.
struct RandomObjectsRule {
  int minCount = 8;
  int maxCount = 14;
  glm::vec2 areaMin{0.0F, 0.0F}; // x and z
  glm::vec2 areaMax{0.0F, 0.0F};
  // The kinds to choose from, looked up when the scenario was read (all of
  // the catalogue's unless the file lists some).
  std::vector<ObjectKind> kinds;
  int maxPerKind = 3; // so one kind doesn't fill the room
};

struct Scenario {
  std::string name;
  std::uint64_t seed = 0;
  // "seed": "fresh" (P7.5): a new seed every run, chosen by the app and
  // printed so the run can be repeated with --seed.
  bool freshSeed = false;
  std::optional<RandomObjectsRule> randomObjects;
  int stepsPerSecond = 120;
  PhysicsEngine engine = PhysicsEngine::Box; // "physics": "box" or "mujoco"
  glm::vec3 gravity{0.0F, -9.81F, 0.0F};     // metres per second squared
  float linearDamping = 0.05F;               // per second; see PhysicsSettings
  float angularDamping = 0.05F; // per second; unused: no engine reads it
  float cellSize = 1.0F;        // spatial hash cell, metres
  ArenaSpec arena;
  std::optional<RoomSpec> room; // P7.6
  // The pixel look (P7.9): draw the scene this many rows tall, scaled up
  // with crisp pixels; 0 for full resolution.
  int pixelHeight = 0;
  std::optional<PusherSpec> pusher;
  std::vector<ObjectSpec> objects;
  std::vector<GenerationRule> generate;
  std::vector<CameraSpec> cameras;
  std::optional<PathSpec> path;     // P7.11
  std::optional<SensorSpec> sensor; // P9.1: see sensorOf
  // How the robot drives when no one is at the keyboard (headless runs,
  // screenshots), in time order; empty: the built-in demo drive.
  std::vector<DriveStep> drive;
  // How long a scripted run lasts (P7.14): headless runs without --ticks go
  // this far, and the window reports the metrics when it gets here.
  std::optional<float> runSeconds;
  std::string outputDirectory = "out";
};

// A problem in a scenario file. The message says which file, where in it (a
// JSON pointer such as /objects/2/size) and what is wrong.
class ScenarioError : public std::runtime_error {
public:
  using std::runtime_error::runtime_error;
};

// The object a kind makes, standing on the floor at the origin, upright,
// coloured by the kind's first colour (if it lists any).
ObjectSpec objectOfKind(const ObjectKind &kind);

// The scenario's sensor (P9.1), or by default one above the arena's front
// edge looking at its centre, seeing the whole floor: at height 0.8 x and
// distance 0.8 x the arena's larger side.
SensorSpec sensorOf(const Scenario &scenario);

// A scenario's run length in ticks (P7.14): run_seconds at its rate,
// rounded; nothing if it doesn't say.
std::optional<std::uint64_t> runTicks(const Scenario &scenario);

// Reads a scenario from JSON text. sourceName starts error messages (usually
// the file's path). Objects given by "kind" are looked up in `catalogue`
// (the project's own, configs/objects.json, if none is given). Throws
// ScenarioError.
Scenario parseScenario(std::string_view json, std::string_view sourceName,
                       const ObjectCatalogue *catalogue = nullptr);

// Reads a scenario file. Throws ScenarioError.
Scenario loadScenario(const std::filesystem::path &path,
                      const ObjectCatalogue *catalogue = nullptr);

// Reads an object catalogue (P7.4) from JSON text or a file. Throws
// ScenarioError.
ObjectCatalogue parseCatalogue(std::string_view json,
                               std::string_view sourceName);
ObjectCatalogue loadCatalogue(const std::filesystem::path &path);

// The project's catalogue, configs/objects.json, read once.
const ObjectCatalogue &defaultCatalogue();

} // namespace rubblesim
