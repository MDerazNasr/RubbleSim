// P4.6: a RubbleSim world becomes a MuJoCo model with the same shapes, sizes,
// masses, materials and places, turned from y-up to z-up.
#include "rubblesim/physics/MujocoModel.h"
#include "rubblesim/sim/Random.h"
#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <cmath>
#include <stdexcept>
#include <string>

using rubblesim::MujocoModel;
using rubblesim::Object;
using rubblesim::Shape;
using rubblesim::toMujoco;

namespace {

constexpr float kStep = 1.0F / 120.0F;

void checkNear(const double *actual, const std::array<double, 3> &expected,
               double tolerance = 1e-6) {
  for (int i = 0; i < 3; ++i) {
    CAPTURE(i);
    CHECK(actual[i] == doctest::Approx(expected[i]).epsilon(tolerance));
  }
}

rubblesim::Scene shapesScene() {
  return rubblesim::buildScene(rubblesim::loadScenario(
      std::string(RUBBLESIM_CONFIG_DIR "/") + "shapes_test.json"));
}

MujocoModel build(const rubblesim::World &world) {
  rubblesim::PhysicsSettings settings;
  return rubblesim::buildMujocoModel(world.state(), settings, kStep);
}

// The MuJoCo body an object became (-1 if none).
int bodyOf(const MujocoModel &mujoco, std::uint32_t objectId) {
  for (const rubblesim::MujocoBinding &binding : mujoco.bodies) {
    if (binding.objectId == objectId) {
      return binding.bodyId;
    }
  }
  return -1;
}

} // namespace

TEST_CASE("Y-up vectors become z-up and back") {
  const std::array<double, 3> up = toMujoco(glm::vec3(0.0F, 1.0F, 0.0F));
  CHECK(up == std::array<double, 3>{0.0, 0.0, 1.0}); // up is up
  // Towards the viewer (our +z) is MuJoCo's -y; x stays x.
  CHECK(toMujoco(glm::vec3(1.0F, 2.0F, 3.0F)) ==
        std::array<double, 3>{1.0, -3.0, 2.0});
  const std::array<double, 3> there = toMujoco(glm::vec3(1.0F, 2.0F, 3.0F));
  CHECK(rubblesim::vectorFromMujoco(there.data()) ==
        glm::vec3(1.0F, 2.0F, 3.0F));
}

// The real test of a rotation conversion: turning a vector and then
// converting it must give the same as converting both and turning in MuJoCo.
TEST_CASE("Rotations turn vectors the same way in both engines") {
  rubblesim::Random random(46);
  for (int trial = 0; trial < 100; ++trial) {
    const glm::quat rotation = rubblesim::rotationFromEulerRadians(
        {random.uniform(-3.2F, 3.2F), random.uniform(-3.2F, 3.2F),
         random.uniform(-3.2F, 3.2F)});
    const glm::vec3 vector{random.uniform(-2.0F, 2.0F),
                           random.uniform(-2.0F, 2.0F),
                           random.uniform(-2.0F, 2.0F)};
    const std::array<double, 4> quaternion = toMujoco(rotation);
    const std::array<double, 3> start = toMujoco(vector);
    std::array<double, 3> turned{};
    mju_rotVecQuat(turned.data(), start.data(), quaternion.data());
    CAPTURE(trial);
    checkNear(turned.data(), toMujoco(rotation * vector), 1e-4);
    const glm::quat back = rubblesim::rotationFromMujoco(quaternion.data());
    CHECK(back == rotation);
  }
}

TEST_CASE("Sizes follow MuJoCo's conventions") {
  // A box's half-sizes, with our y (height) as MuJoCo's z.
  CHECK(rubblesim::mujocoGeomSize(Shape::Box, {2.0F, 4.0F, 6.0F}) ==
        std::array<double, 3>{1.0, 3.0, 2.0});
  CHECK(rubblesim::mujocoGeomSize(Shape::Sphere, {0.22F, 0.22F, 0.22F})[0] ==
        doctest::Approx(0.11));
  // Cylinder: radius and half the length.
  const auto cylinder =
      rubblesim::mujocoGeomSize(Shape::Cylinder, {0.1F, 1.0F, 0.1F});
  CHECK(cylinder[0] == doctest::Approx(0.05));
  CHECK(cylinder[1] == doctest::Approx(0.5));
  // Capsule 0.2 wide and 0.8 long with its ends: the straight part is 0.6,
  // so MuJoCo's half-length is 0.3.
  const auto capsule =
      rubblesim::mujocoGeomSize(Shape::Capsule, {0.2F, 0.8F, 0.2F});
  CHECK(capsule[0] == doctest::Approx(0.1));
  CHECK(capsule[1] == doctest::Approx(0.3));
}

TEST_CASE("The shapes scene compiles into the right bodies") {
  const rubblesim::Scene scene = shapesScene();
  const MujocoModel mujoco = build(scene.world);
  const mjModel &model = *mujoco.model;

  int loose = 0;
  int statics = 0;
  for (const Object &object : scene.world.objects()) {
    loose += !object.isStatic && !object.isKinematic ? 1 : 0;
    statics += object.isStatic ? 1 : 0;
  }
  CHECK(loose == 7);
  // The world body, one per free object, and the pusher.
  CHECK(model.nbody == 1 + loose + 1);
  // One free joint each, and the pusher's two sliding joints and hinge.
  CHECK(model.njnt == loose + 3);
  CHECK(model.nv == 6 * loose + 3); // six ways to move each, three for it
  CHECK(model.nu == 3);             // its three motors
  CHECK(model.nmocap == 0);
  // The ground, the statics, and one shape per body.
  CHECK(model.ngeom == 1 + statics + loose + 1);
  CHECK(mujoco.bodies.size() == static_cast<std::size_t>(loose + 1));

  CHECK(model.opt.timestep ==
        doctest::Approx(kStep / rubblesim::kMujocoSubsteps));
  CHECK(model.opt.integrator == mjINT_IMPLICITFAST);
  checkNear(model.opt.gravity, {0.0, 0.0, -9.81});
  CHECK((model.opt.enableflags & mjENBL_SLEEP) != 0);
}

TEST_CASE("Every free object keeps its place, shape, mass and material") {
  const rubblesim::Scene scene = shapesScene();
  const MujocoModel mujoco = build(scene.world);
  const mjModel &model = *mujoco.model;
  for (const Object &object : scene.world.objects()) {
    if (object.isStatic || object.isKinematic) {
      continue;
    }
    CAPTURE(object.id);
    const int body = bodyOf(mujoco, object.id);
    REQUIRE(body > 0);
    checkNear(model.body_pos + 3 * body, toMujoco(object.transform.position));
    CHECK(model.body_mass[body] == doctest::Approx(object.mass));
    const int geom = model.body_geomadr[body];
    CHECK(model.body_geomnum[body] == 1);
    checkNear(model.geom_size + 3 * geom,
              rubblesim::mujocoGeomSize(object.shape, object.transform.scale));
    CHECK(model.geom_friction[3 * geom] == doctest::Approx(object.friction));
    CHECK(model.geom_friction[3 * geom + 2] ==
          doctest::Approx(object.rollingFriction));
    CHECK(model.geom_condim[geom] == 6);
  }
}

TEST_CASE("The pusher is driven by motors; walls are fixed to the world") {
  const rubblesim::Scene scene = shapesScene();
  const MujocoModel mujoco = build(scene.world);
  const mjModel &model = *mujoco.model;
  const std::uint32_t pusherId = scene.world.pusher()->objectId;
  int driven = 0;
  for (const rubblesim::MujocoBinding &binding : mujoco.bodies) {
    if (binding.driven) {
      ++driven;
      CHECK(binding.objectId == pusherId);
      CHECK(model.body_jntnum[binding.bodyId] == 3);
      CHECK(model.jnt_type[model.body_jntadr[binding.bodyId]] == mjJNT_SLIDE);
      CHECK(model.jnt_type[model.body_jntadr[binding.bodyId] + 2] ==
            mjJNT_HINGE);
      // Its first motor moves its first joint.
      CHECK(model.actuator_trnid[2 * binding.actuatorAddress] ==
            model.body_jntadr[binding.bodyId]);
      CHECK(model.body_mass[binding.bodyId] ==
            doctest::Approx(rubblesim::kPusherMassKg));
    } else {
      CHECK(model.body_jntnum[binding.bodyId] == 1);
      CHECK(model.jnt_type[model.body_jntadr[binding.bodyId]] == mjJNT_FREE);
    }
  }
  CHECK(driven == 1);

  // The blade stands on the ground but never touches it: no contact to slow
  // it, and none to report.
  rubblesim::MujocoDataPtr data(mj_makeData(&model));
  mj_forward(&model, data.get());
  const int ground = mj_name2id(&model, mjOBJ_GEOM, "ground");
  const std::string bladeName = "object" + std::to_string(pusherId);
  const int blade =
      model.body_geomadr[mj_name2id(&model, mjOBJ_BODY, bladeName.c_str())];
  REQUIRE(model.geom_bodyid[blade] != 0);
  for (int i = 0; i < data->ncon; ++i) {
    const mjContact &contact = data->contact[i];
    CHECK_FALSE(((contact.geom[0] == blade && contact.geom[1] == ground) ||
                 (contact.geom[0] == ground && contact.geom[1] == blade)));
  }
  // Without the groups it would: the check above can fail.
  CHECK((model.geom_contype[blade] & model.geom_conaffinity[ground]) == 0);
  CHECK((model.geom_contype[ground] & model.geom_conaffinity[blade]) == 0);
  // A wall is a geom of the world body (body 0), not a body of its own.
  const int wall = mj_name2id(mujoco.model.get(), mjOBJ_GEOM, "object1");
  REQUIRE(wall >= 0);
  CHECK(mujoco.model->geom_bodyid[wall] == 0);
  CHECK(mj_name2id(mujoco.model.get(), mjOBJ_BODY, "object1") == -1);
}

// End to end through the axes: the lead pipe lies along x (a cylinder,
// whose own axis is y, turned 90 degrees about z). MuJoCo's cylinders run
// along their own z, so its axis in the world must come out along x too.
TEST_CASE("A lying pipe lies the same way in MuJoCo") {
  const rubblesim::Scene scene = shapesScene();
  const MujocoModel mujoco = build(scene.world);
  const mjModel &model = *mujoco.model;
  rubblesim::MujocoDataPtr data(mj_makeData(&model));
  mj_forward(&model, data.get());
  int pipe = -1;
  for (const Object &object : scene.world.objects()) {
    if (object.shape == Shape::Cylinder && !object.isStatic) {
      pipe = static_cast<int>(object.id);
    }
  }
  REQUIRE(pipe >= 0);
  const int geom = model.body_geomadr[bodyOf(mujoco, pipe)];
  const double *matrix = data->geom_xmat + 9 * geom; // rows of a 3x3
  // The geom's own z axis is the third column.
  CHECK(std::abs(matrix[2]) == doctest::Approx(1.0)); // along world x
  CHECK(matrix[5] == doctest::Approx(0.0).epsilon(1e-6));
  CHECK(matrix[8] == doctest::Approx(0.0).epsilon(1e-6));
}

// MuJoCo's contacts are springs. Left at their default damping they barely
// bounce, whatever the object's restitution: bouncy springs are unstable at
// 120 steps a second (P4.6 lesson).
TEST_CASE("A dropped ball barely bounces, even a bouncy one") {
  for (float height : {0.3F, 1.0F}) {
    rubblesim::World world;
    Object ball;
    ball.shape = Shape::Sphere;
    ball.transform.position = {0.0F, height + 0.1F, 0.0F};
    ball.transform.scale = glm::vec3(0.2F);
    ball.restitution = 0.9F;
    world.addObject(ball);
    const MujocoModel mujoco = build(world);
    rubblesim::MujocoDataPtr data(mj_makeData(mujoco.model.get()));
    double fastestDown = 0.0;
    double fastestUp = 0.0;
    // 2 s of MuJoCo's own steps.
    for (int step = 0; step < 240 * rubblesim::kMujocoSubsteps; ++step) {
      mj_step(mujoco.model.get(), data.get());
      const double up = data->qvel[2]; // free joint: linear velocity first
      if (fastestUp == 0.0 && up < 0.0) {
        fastestDown = std::max(fastestDown, -up);
      }
      fastestUp = std::max(fastestUp, up);
    }
    CAPTURE(height);
    CAPTURE(fastestDown);
    CAPTURE(fastestUp);
    CHECK(fastestDown > 2.0); // it really fell
    CHECK(fastestUp / fastestDown < 0.15);
    // And it comes to rest on the ground: centre one radius above it.
    CHECK(data->qpos[2] == doctest::Approx(0.1).epsilon(0.02));
  }
}

// The ground has MuJoCo's default friction (1), but a free object's own
// material must decide: a frictionless block slides on at full speed.
TEST_CASE("Against the ground, the object's own friction decides") {
  for (float friction : {0.0F, 0.5F}) {
    rubblesim::World world;
    Object block;
    block.transform.position = {0.0F, 0.1F, 0.0F};
    block.transform.scale = {0.4F, 0.2F, 0.4F};
    block.friction = friction;
    world.addObject(block);
    const MujocoModel mujoco = build(world);
    rubblesim::MujocoDataPtr data(mj_makeData(mujoco.model.get()));
    data->qvel[0] = 1.0; // sliding along x at 1 m/s
    // Half a second of MuJoCo's own steps.
    for (int step = 0; step < 60 * rubblesim::kMujocoSubsteps; ++step) {
      mj_step(mujoco.model.get(), data.get());
    }
    CAPTURE(friction);
    if (friction == 0.0F) {
      CHECK(data->qvel[0] == doctest::Approx(1.0).epsilon(0.01));
    } else {
      // Friction 0.5 stops it in v / (mu g) = 0.2 s.
      CHECK(std::abs(data->qvel[0]) < 0.01);
    }
  }
}

TEST_CASE("A shape MuJoCo can't build is reported") {
  rubblesim::World world;
  Object capsule;
  capsule.shape = Shape::Capsule;
  capsule.transform.scale = {1.0F, 0.2F, 1.0F}; // shorter than it is wide
  world.addObject(capsule);
  CHECK_THROWS_AS(build(world), std::runtime_error);
}
