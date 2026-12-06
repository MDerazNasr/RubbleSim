#pragma once

#include <string>

namespace rubblesim {

// The CPU's name as the operating system reports it, e.g. "Apple M2 Pro"
// (P8.3), with its core count; "unknown CPU" where we can't ask.
std::string cpuName();

} // namespace rubblesim
