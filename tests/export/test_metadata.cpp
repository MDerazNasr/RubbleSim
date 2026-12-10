// P9.8: metadata.json.
#include "rubblesim/export/Metadata.h"

#include <doctest/doctest.h>

#include <nlohmann/json.hpp>

#include <vector>

using nlohmann::json;

TEST_CASE("Intrinsics: focal length from the field of view") {
  rubblesim::SensorSpec sensor;
  sensor.verticalFovDegrees = 90.0F; // tan 45 = 1: fy is half the height
  sensor.width = 640;
  sensor.height = 480;
  const rubblesim::Intrinsics k = rubblesim::intrinsicsOf(sensor);
  CHECK(k.fy == doctest::Approx(240.0));
  CHECK(k.fx == doctest::Approx(240.0)); // square pixels
  CHECK(k.cx == 320.0);
  CHECK(k.cy == 240.0);
  sensor.verticalFovDegrees = 60.0F; // tan 30 = 0.577: fy = 240 / 0.577
  CHECK(rubblesim::intrinsicsOf(sensor).fy ==
        doctest::Approx(415.692).epsilon(1e-5));
}

TEST_CASE("Metadata: the scope's fields and how to read the exports") {
  std::vector<rubblesim::Object> objects(4);
  objects[0].isStatic = true;                    // floor: a box
  objects[1].shape = rubblesim::Shape::Cylinder; // a pipe
  objects[2].shape = rubblesim::Shape::Sphere;   // a ball
  objects[3].isKinematic = true;                 // the blade: a box
  rubblesim::MetadataInput input;
  input.scenarioName = "Test";
  input.seed = 42;
  input.objects = objects;
  rubblesim::PusherSpec robot;
  robot.width = 1.5F;
  input.robot = robot;
  input.robotModel = true;
  input.timestepSeconds = 1.0 / 120.0;
  input.frameCount = 900;
  input.physicsEngine = "mujoco";
  input.grid = rubblesim::GridInfo{0.1F, -4.0F, -5.0F, 80, 100};
  input.outputs = {{"rgb", "frames/rgb/frame_0900.png", "png"},
                   {"depth", "frames/depth/frame_0900.pgm", "pgm16"}};
  input.buildType = "optimised";
  input.version = "0.1.0";
  const json m = json::parse(rubblesim::metadataJson(input));
  // Every field the scope asks for.
  for (const char *field :
       {"scenario_name", "scenario_seed", "object_count", "object_types",
        "robot_tool_type", "simulation_dt", "frame_count", "camera_params",
        "benchmark_enabled", "exported_outputs"}) {
    CAPTURE(field);
    CHECK(m.contains(field));
  }
  CHECK(m["scenario_name"] == "Test");
  CHECK(m["scenario_seed"] == 42);
  CHECK(m["object_count"] == 4);
  CHECK(m["object_types"] ==
        json({{"box", 2}, {"cylinder", 1}, {"sphere", 1}}));
  CHECK(m["free_object_count"] == 2);
  CHECK(m["robot_tool_type"]["type"] == "box_blade");
  CHECK(m["robot_tool_type"]["width"] == 1.5);
  CHECK(m["robot_tool_type"]["drawn_as_robot"] == true);
  CHECK(m["simulation_dt"] == doctest::Approx(1.0 / 120.0));
  CHECK(m["frame_count"] == 900);
  CHECK(m["physics_engine"] == "mujoco");
  CHECK(m["camera_params"]["width"] == 640);
  CHECK(m["camera_params"]["intrinsics"]["cx"] == 320.0);
  CHECK(m["camera_params"]["image_origin"] == "top_left");
  CHECK(m["benchmark_enabled"] == false);
  REQUIRE(m["exported_outputs"].size() == 2);
  CHECK(m["exported_outputs"][1] ==
        json({{"kind", "depth"},
              {"path", "frames/depth/frame_0900.pgm"},
              {"format", "pgm16"}}));
  const json &grid = m["conventions"]["floor_grid"];
  CHECK(grid["origin_xz"] == json::array({-4.0, -5.0}));
  CHECK(grid["width"] == 80);
  CHECK(grid["occupancy_legend"]["cleared"] == json::array({90, 220, 110}));
  CHECK(m["conventions"]["depth"]["unit"] == "millimetre");
  CHECK(m["conventions"]["object_id"]["background"] == 0);
  // No robot, no grid: said plainly.
  input.robot.reset();
  input.grid.reset();
  const json bare = json::parse(rubblesim::metadataJson(input));
  CHECK(bare["robot_tool_type"].is_null());
  CHECK_FALSE(bare["conventions"].contains("floor_grid"));
}
