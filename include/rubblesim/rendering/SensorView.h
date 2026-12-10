#pragma once

#include "rubblesim/rendering/DebugLines.h"
#include "rubblesim/rendering/Image.h"
#include "rubblesim/sim/Contact.h"
#include "rubblesim/sim/Scenario.h"

#include <glm/vec3.hpp>

#include <array>
#include <optional>
#include <span>
#include <string_view>

namespace rubblesim {

// The sensor in the app (P9.10): what its camera covers, drawn in the main
// view, and its outputs shown live in a window. No OpenGL here: the
// geometry and the pictures are tested in the core.

// What the sensor window shows: the camera's picture, its depth, the
// object-ID mask, or the picture with this step's contacts marked.
enum class SensorMode { Camera, Depth, ObjectIds, Contacts };
inline constexpr std::array<SensorMode, 4> kSensorModes = {
    SensorMode::Camera, SensorMode::Depth, SensorMode::ObjectIds,
    SensorMode::Contacts};

// One word for the command line ("camera", "depth", "ids", "contacts") and
// a title for the window.
std::string_view sensorModeName(SensorMode mode);
std::string_view sensorModeTitle(SensorMode mode);
std::optional<SensorMode> sensorModeNamed(std::string_view name);

// The image's four corners `distance` metres in front of the lens, in world
// space, in image order: top-left, top-right, bottom-right, bottom-left.
// Every point of the rectangle they make lands on the same place in the
// picture as the corresponding fraction of the image.
std::array<glm::vec3, 4> frustumCorners(const SensorSpec &sensor,
                                        float distance);

// The sensor's view as lines (P9.10): from the lens to each corner of the
// image where it meets the look-at point, that rectangle, a triangle on
// its top edge (which way is up in the picture), and a cross at the
// look-at point. On top, so walls don't hide it.
void addSensorFrustum(DebugLines &lines, const SensorSpec &sensor);

// The frustum's colour: magenta, unused by any other overlay.
inline constexpr glm::vec3 kSensorColour{1.0F, 0.35F, 0.85F};

// Marks each contact the sensor can see on its picture: a square at the
// projected point, larger for a harder push (3 pixels across for a touch,
// up to 21), red-orange with a dark rim so it reads on any background.
// Contacts behind the camera or outside the picture are skipped. Returns
// how many were marked.
std::size_t markContacts(Image &picture, const SensorSpec &sensor,
                         std::span<const Contact> contacts);

} // namespace rubblesim
