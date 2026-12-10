#pragma once

#include "rubblesim/rendering/Camera.h"
#include "rubblesim/sim/Scenario.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <optional>

namespace rubblesim {

// The sensor (P9.1) as a camera for the renderer.
Camera sensorCamera(const SensorSpec &sensor);

// Where a world point lands in the sensor's image, in pixels from the
// image's top-left corner (x right, y down), the way image files count; the
// centre of the top-left pixel is (0.5, 0.5). Nothing if the point is
// behind the camera, nearer than near, beyond far, or outside the image.
std::optional<glm::vec2> projectToPixel(const SensorSpec &sensor,
                                        const glm::vec3 &point);

} // namespace rubblesim
