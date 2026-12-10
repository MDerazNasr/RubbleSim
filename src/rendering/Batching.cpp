#include "rubblesim/rendering/Batching.h"

#include "rubblesim/rendering/DrawParts.h"
#include "rubblesim/sim/Transform.h"

#include <glm/gtc/type_ptr.hpp>

#include <algorithm>

namespace rubblesim {

Batches batchItems(std::span<const DrawItem> items) {
  Batches result;
  for (std::size_t i = 0; i < items.size(); ++i) {
    const DrawItem &item = items[i];
    if (item.flat) {
      result.flat.push_back(i);
      continue;
    }
    for (const DrawPart &part : drawParts(item.shape, item.transform)) {
      // A handful of batches a frame: a linear search is fastest here.
      auto batch = std::find_if(result.batches.begin(), result.batches.end(),
                                [&](const DrawBatch &b) {
                                  return b.mesh == part.mesh &&
                                         b.texture == item.texture &&
                                         b.tileMetres == item.tileMetres;
                                });
      if (batch == result.batches.end()) {
        result.batches.push_back(
            {part.mesh, item.texture, item.tileMetres, {}});
        batch = std::prev(result.batches.end());
      }
      const glm::mat4 model = modelMatrix(part.transform);
      const glm::mat3 normals = normalMatrix(model);
      InstanceData instance{};
      std::copy_n(glm::value_ptr(model), 16, instance.model);
      std::copy_n(glm::value_ptr(normals), 9, instance.normalMatrix);
      std::copy_n(glm::value_ptr(item.color), 3, instance.color);
      instance.maskId = item.maskId;
      batch->instances.push_back(instance);
    }
  }
  return result;
}

} // namespace rubblesim
