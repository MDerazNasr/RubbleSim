#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace rubblesim {

// The debug overlays that can be switched on and off (P5.9), by number key,
// by checkbox in the panel, or with --show / --hide on the command line.
enum class Overlay {
  Bounds,       // 1: boxes coloured by state (P5.2)
  Contacts,     // 2: contact points and normal arrows (P5.3)
  ContactGraph, // 3: links between touching objects (P5.6)
  Velocities,   // 4: velocity arrows (P5.4)
  Trails,       // 5: recent paths (P5.8)
  GridCells,    // 6: occupied broadphase cells (P5.5)
  Labels,       // 7: object ids (P5.7)
  Axes,         // 8: the world's x, y, z axes (P5.1)
  Occupancy,    // 9: the floor map's occupied, robot and cleared cells (P7.10)
  Sensor,       // 0: the sensor's frustum and its live view (P9.10)
};
inline constexpr std::size_t kOverlayCount = 10;

struct OverlayInfo {
  Overlay overlay;
  std::string_view name;  // for --show / --hide: one word, lower case
  std::string_view title; // for the panel
  char key;               // number key that switches it
  bool onAtStart;
};

// Every overlay, in key order.
std::span<const OverlayInfo> overlayList();
const OverlayInfo &overlayInfo(Overlay overlay);

// The overlay called `name` (as in OverlayInfo::name), if there is one.
std::optional<Overlay> overlayNamed(std::string_view name);

// The everyday debugging set, "--show debug" (P10.1): bounds, contacts, the
// contact graph, velocities, trails, labels and axes, the set that was on
// at the start before Phase 10.
std::span<const Overlay> debugOverlays();

// Which overlays are on. All off at the start (P10.1), so a first look shows
// the scene itself; keys 0 to 9, the panel or --show turn them on.
class OverlaySettings {
public:
  OverlaySettings();

  bool isOn(Overlay overlay) const { return on[index(overlay)]; }
  void set(Overlay overlay, bool value) { on[index(overlay)] = value; }
  void toggle(Overlay overlay) { on[index(overlay)] = !on[index(overlay)]; }

private:
  static std::size_t index(Overlay overlay) {
    return static_cast<std::size_t>(overlay);
  }
  std::array<bool, kOverlayCount> on{};
};

} // namespace rubblesim
