// P5.9: which debug overlays are on.
#include "rubblesim/rendering/Overlays.h"

#include <doctest/doctest.h>

#include <set>
#include <string>

using rubblesim::Overlay;
using rubblesim::OverlaySettings;

TEST_CASE("Every overlay has its own name, title and number key") {
  const auto list = rubblesim::overlayList();
  REQUIRE(list.size() == rubblesim::kOverlayCount);
  std::set<std::string> names;
  std::set<std::string> titles;
  std::set<char> keys;
  for (std::size_t i = 0; i < list.size(); ++i) {
    // In enum order, so overlayInfo can index the list.
    CHECK(static_cast<std::size_t>(list[i].overlay) == i);
    CHECK(&rubblesim::overlayInfo(list[i].overlay) == &list[i]);
    names.emplace(list[i].name);
    titles.emplace(list[i].title);
    keys.insert(list[i].key);
    // Keys 1 to 9, then 0 for the tenth, as on the keyboard.
    CHECK(list[i].key == static_cast<char>(i < 9 ? '1' + i : '0'));
    CHECK(rubblesim::overlayNamed(list[i].name) == list[i].overlay);
  }
  CHECK(names.size() == list.size());
  CHECK(titles.size() == list.size());
  CHECK(keys.size() == list.size());
  CHECK_FALSE(rubblesim::overlayNamed("Grid")); // names are lower case
  CHECK_FALSE(rubblesim::overlayNamed(""));
}

TEST_CASE("Everything starts on except the grid cells, floor map and sensor") {
  const OverlaySettings settings;
  for (const auto &info : rubblesim::overlayList()) {
    CAPTURE(std::string(info.name));
    CHECK(settings.isOn(info.overlay) == (info.overlay != Overlay::GridCells &&
                                          info.overlay != Overlay::Occupancy &&
                                          info.overlay != Overlay::Sensor));
  }
}

TEST_CASE("Overlays switch one at a time") {
  OverlaySettings settings;
  settings.toggle(Overlay::Trails);
  CHECK_FALSE(settings.isOn(Overlay::Trails));
  CHECK(settings.isOn(Overlay::Velocities)); // the others are untouched
  settings.toggle(Overlay::Trails);
  CHECK(settings.isOn(Overlay::Trails));
  settings.set(Overlay::GridCells, true);
  CHECK(settings.isOn(Overlay::GridCells));
  settings.set(Overlay::GridCells, true); // set, not toggle: stays on
  CHECK(settings.isOn(Overlay::GridCells));
}
