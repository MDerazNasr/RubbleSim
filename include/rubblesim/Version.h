#pragma once

#include <string_view>

namespace rubblesim {

// The project version from CMakeLists.txt, for example "0.1.0". Benchmark and
// export files record it so results can be traced to the code that made them.
std::string_view versionString();

} // namespace rubblesim
