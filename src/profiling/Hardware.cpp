#include "rubblesim/profiling/Hardware.h"

#include <thread>

#if defined(__APPLE__)
#include <sys/sysctl.h>
#endif

namespace rubblesim {

std::string cpuName() {
  std::string name = "unknown CPU";
#if defined(__APPLE__)
  char brand[256] = {};
  std::size_t size = sizeof(brand);
  if (sysctlbyname("machdep.cpu.brand_string", brand, &size, nullptr, 0) == 0 &&
      brand[0] != '\0') {
    name = brand;
  }
#endif
  const unsigned int cores = std::thread::hardware_concurrency();
  if (cores > 0) {
    name += " (" + std::to_string(cores) + " cores)";
  }
  return name;
}

} // namespace rubblesim
