// P8.6: grouping a frame's shapes into instanced draw calls.
#include "rubblesim/rendering/Batching.h"

#include "rubblesim/sim/Transform.h"

#include <doctest/doctest.h>

#include <glm/gtc/type_ptr.hpp>

#include <vector>

using rubblesim::DrawItem;
using rubblesim::Shape;

namespace {

DrawItem item(Shape shape, float x, const std::string &texture = "",
              float tile = 0.0F) {
  DrawItem d;
  d.shape = shape;
  d.transform.position = {x, 0.5F, 0.0F};
  d.transform.scale = {1.0F, 2.0F, 0.5F};
  d.transform.rotation =
      glm::angleAxis(0.3F * x, glm::normalize(glm::vec3(0.0F, 1.0F, 0.2F)));
  d.color = {0.1F * x, 0.2F, 0.3F};
  d.texture = texture;
  d.tileMetres = tile;
  return d;
}

} // namespace

TEST_CASE("Shapes group by mesh, texture and tiling, in first-seen order") {
  std::vector<DrawItem> items{
      item(Shape::Box, 1.0F, "crate.png"),
      item(Shape::Sphere, 2.0F),
      item(Shape::Box, 3.0F, "crate.png"),
      item(Shape::Box, 4.0F),                    // no texture: its own batch
      item(Shape::Box, 5.0F, "crate.png", 1.0F), // tiled: its own batch
      item(Shape::Sphere, 6.0F),
  };
  DrawItem decal = item(Shape::Box, 7.0F, "window.png");
  decal.flat = true;
  items.push_back(decal);

  const rubblesim::Batches result = rubblesim::batchItems(items);
  REQUIRE(result.batches.size() == 4);
  CHECK(result.batches[0].mesh == Shape::Box);
  CHECK(result.batches[0].texture == "crate.png");
  CHECK(result.batches[0].instances.size() == 2);
  CHECK(result.batches[1].mesh == Shape::Sphere);
  CHECK(result.batches[1].instances.size() == 2);
  CHECK(result.batches[2].texture.empty());
  CHECK(result.batches[3].tileMetres == 1.0F);
  // The decal isn't batched: drawn on its own.
  REQUIRE(result.flat.size() == 1);
  CHECK(result.flat[0] == 6);
  // Nothing lost: 6 shapes, 6 copies.
  std::size_t copies = 0;
  for (const auto &batch : result.batches) {
    copies += batch.instances.size();
  }
  CHECK(copies == 6);
}

TEST_CASE("Each copy carries its own matrices and colour, laid out for GL") {
  const std::vector<DrawItem> items{item(Shape::Box, 1.0F),
                                    item(Shape::Box, 3.0F)};
  const rubblesim::Batches result = rubblesim::batchItems(items);
  REQUIRE(result.batches.size() == 1);
  REQUIRE(result.batches[0].instances.size() == 2);
  for (std::size_t i = 0; i < 2; ++i) {
    const rubblesim::InstanceData &copy = result.batches[0].instances[i];
    const glm::mat4 model = rubblesim::modelMatrix(items[i].transform);
    const glm::mat3 normals = rubblesim::normalMatrix(model);
    // Column by column, as glm stores them and the shader reads them.
    for (int k = 0; k < 16; ++k) {
      CHECK(copy.model[k] == glm::value_ptr(model)[k]);
    }
    for (int k = 0; k < 9; ++k) {
      CHECK(copy.normalMatrix[k] == glm::value_ptr(normals)[k]);
    }
    CHECK(copy.color[0] == items[i].color.r);
    CHECK(copy.color[1] == items[i].color.g);
    CHECK(copy.color[2] == items[i].color.b);
  }
  // The translation is in the last column: elements 12 to 14.
  CHECK(result.batches[0].instances[1].model[12] == 3.0F);
}

TEST_CASE("A capsule becomes a cylinder copy and two sphere copies") {
  const std::vector<DrawItem> items{item(Shape::Capsule, 1.0F)};
  const rubblesim::Batches result = rubblesim::batchItems(items);
  REQUIRE(result.batches.size() == 2);
  std::size_t spheres = 0;
  std::size_t cylinders = 0;
  for (const auto &batch : result.batches) {
    (batch.mesh == Shape::Sphere ? spheres : cylinders) +=
        batch.instances.size();
    CHECK(batch.mesh != Shape::Capsule);
  }
  CHECK(spheres == 2);
  CHECK(cylinders == 1);
  CHECK(rubblesim::batchItems({}).batches.empty());
}
