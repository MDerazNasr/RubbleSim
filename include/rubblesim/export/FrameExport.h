#pragma once

#include "rubblesim/sim/FrameSnapshot.h"

#include <filesystem>
#include <string>

namespace rubblesim {

// One frame's state as JSON for other tools (P9.7), in the fields the
// project scope lists. Units: metres, seconds, kilograms; orientations as
// unit quaternions. Every value is written exactly: a float becomes the
// shortest decimal that reads back to the same float's double, so two runs
// that agree bit for bit give byte-identical files (P9.11 relies on it).

// "poses": every object's id, shape, size, position, orientation, velocities,
// mass, friction, restitution, static/sleeping flags and bounding box, plus
// which object is the robot.
std::string posesJson(const FrameSnapshot &frame);

// "contacts": every touching pair this frame (the scope's names: frame_id,
// contact_pairs, object_a, object_b, contact_position, contact_normal,
// contact_strength_proxy = the impulse along the normal, newton-seconds),
// plus their relative velocity, overlap depth and friction impulse.
std::string contactsJson(const FrameSnapshot &frame);

// The shape's name in the files: "box", "cylinder", "sphere", "capsule".
const char *shapeName(Shape shape);

// Writes text to a file; throws std::runtime_error naming it if it can't.
void writeText(const std::filesystem::path &path, const std::string &text);

} // namespace rubblesim
