#include "rubblesim/rendering/Overlays.h"

#include <algorithm>

namespace rubblesim {

namespace {

constexpr std::array<OverlayInfo, kOverlayCount> kOverlays{{
    {Overlay::Bounds, "bounds", "Bounds and state", '1', true},
    {Overlay::Contacts, "contacts", "Contacts and normals", '2', true},
    {Overlay::ContactGraph, "graph", "Contact graph", '3', true},
    {Overlay::Velocities, "velocity", "Velocity arrows", '4', true},
    {Overlay::Trails, "trails", "Trails", '5', true},
    {Overlay::GridCells, "grid", "Grid cells", '6', false},
    {Overlay::Labels, "labels", "Object ids", '7', true},
    {Overlay::Axes, "axes", "Axes", '8', true},
    {Overlay::Occupancy, "occupancy", "Occupancy map", '9', false},
    {Overlay::Sensor, "sensor", "Sensor camera", '0', false},
}};

} // namespace

std::span<const OverlayInfo> overlayList() { return kOverlays; }

const OverlayInfo &overlayInfo(Overlay overlay) {
  return kOverlays[static_cast<std::size_t>(overlay)];
}

std::optional<Overlay> overlayNamed(std::string_view name) {
  const auto found = std::find_if(
      kOverlays.begin(), kOverlays.end(),
      [name](const OverlayInfo &info) { return info.name == name; });
  if (found == kOverlays.end()) {
    return std::nullopt;
  }
  return found->overlay;
}

OverlaySettings::OverlaySettings() {
  for (const OverlayInfo &info : kOverlays) {
    set(info.overlay, info.onAtStart);
  }
}

} // namespace rubblesim
