// P4.2: MuJoCo is fetched, built and linked. Nothing in RubbleSim uses it yet;
// these tests only prove the library is there and works.
#include "rubblesim/physics/MujocoInfo.h"

#include <doctest/doctest.h>
#include <mujoco/mujoco.h>

#include <string>

TEST_CASE("The pinned MuJoCo version is linked, matching its headers") {
  CHECK(std::string(rubblesim::mujocoVersion()) == "4.1.0");
  CHECK(rubblesim::mujocoHeadersMatchLibrary());
}

TEST_CASE("MuJoCo builds a scene in code and steps it") {
  // A ball 10 m up, no floor, falling for one second at 120 steps per second.
  mjSpec *spec = mj_makeSpec();
  REQUIRE(spec != nullptr);
  spec->option.timestep = 1.0 / 120.0;
  mjsBody *ball = mjs_addBody(mjs_findBody(spec, "world"), nullptr);
  ball->pos[2] = 10.0; // MuJoCo is Z-up
  mjs_addFreeJoint(ball);
  mjsGeom *shape = mjs_addGeom(ball, nullptr);
  shape->type = mjGEOM_SPHERE;
  shape->size[0] = 0.1;

  mjModel *model = mj_compile(spec, nullptr);
  REQUIRE(model != nullptr);
  mjData *data = mj_makeData(model);
  for (int step = 0; step < 120; ++step) {
    mj_step(model, data);
  }
  // Free fall: 1/2 g t^2 = 4.9 m. Stepping adds a little (half a step's worth,
  // about 0.04 m), as with our own integrator (P3.2).
  const double fallen = 10.0 - data->qpos[2];
  CHECK(fallen > 4.9);
  CHECK(fallen < 5.0);
  CHECK(data->qvel[2] == doctest::Approx(-9.81).epsilon(0.001));

  mj_deleteData(data);
  mj_deleteModel(model);
  mj_deleteSpec(spec);
}
