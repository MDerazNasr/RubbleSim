#include "rubblesim/physics/MujocoInfo.h"

#include <mujoco/mujoco.h>

namespace rubblesim {

std::string_view mujocoVersion() { return mj_versionString(); }

// mjVERSION_HEADER is baked in when this file is compiled; mj_version() asks
// the library that was linked. MuJoCo's documentation recommends this check.
bool mujocoHeadersMatchLibrary() { return mj_version() == mjVERSION_HEADER; }

} // namespace rubblesim
