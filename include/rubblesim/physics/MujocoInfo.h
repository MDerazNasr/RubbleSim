#pragma once

#include <string_view>

namespace rubblesim {

// MuJoCo is RubbleSim's second physics engine (Phase 4, decision D38). Only
// the core library talks to it, and no core header includes MuJoCo's headers,
// so the rest of the program never depends on it directly.

// The version of the MuJoCo library actually linked, for example "4.1.0".
std::string_view mujocoVersion();

// True when the MuJoCo headers we compiled against match the library we
// linked. A mismatch means a stale build: structures could have different
// layouts, so nothing should be simulated.
bool mujocoHeadersMatchLibrary();

} // namespace rubblesim
