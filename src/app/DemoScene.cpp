#include "rubblesim/app/DemoScene.h"

#include <glm/gtc/constants.hpp>

namespace rubblesim {

std::vector<DrawItem> makeDemoScene() {
  const glm::vec3 none{0.0F, 0.0F, 0.0F};
  const glm::vec3 wallColor{0.34F, 0.36F, 0.40F};

  return {
      // Floor, reaching under the walls. Its top is 1 cm below the grid at y =
      // 0: at the same
      // height the two would flicker (z-fighting).
      {Shape::Box,
       {{0.0F, -0.06F, 0.0F}, none, {10.4F, 0.1F, 10.4F}},
       {0.16F, 0.18F, 0.20F}},

      // Walls, 1 m high and 0.2 m thick, around a 10 x 10 m area. They stand 1
      // cm
      // outside it so the grid's outer lines don't flicker against them.
      {Shape::Box,
       {{0.0F, 0.5F, -5.11F}, none, {10.42F, 1.0F, 0.2F}},
       wallColor},
      {Shape::Box,
       {{0.0F, 0.5F, 5.11F}, none, {10.42F, 1.0F, 0.2F}},
       wallColor},
      {Shape::Box,
       {{-5.11F, 0.5F, 0.0F}, none, {0.2F, 1.0F, 10.02F}},
       wallColor},
      {Shape::Box,
       {{5.11F, 0.5F, 0.0F}, none, {0.2F, 1.0F, 10.02F}},
       wallColor},

      // Crate, plank, pipe (a cylinder laid down by a quarter turn) and drum.
      {Shape::Box,
       {{0.0F, 0.5F, 0.0F}, none, {1.0F, 1.0F, 1.0F}},
       {0.85F, 0.45F, 0.20F}},
      {Shape::Box,
       {{-1.3F, 0.45F, 0.9F}, {0.0F, 0.5F, 0.4F}, {1.6F, 0.2F, 0.5F}},
       {0.35F, 0.55F, 0.75F}},
      {Shape::Cylinder,
       {{-2.6F, 0.2F, -1.0F},
        {glm::half_pi<float>(), 0.6F, 0.0F},
        {0.4F, 1.8F, 0.4F}},
       {0.55F, 0.60F, 0.62F}},
      {Shape::Cylinder,
       {{1.3F, 0.4F, -2.3F}, none, {0.6F, 0.8F, 0.6F}},
       {0.75F, 0.25F, 0.22F}},
  };
}

} // namespace rubblesim
