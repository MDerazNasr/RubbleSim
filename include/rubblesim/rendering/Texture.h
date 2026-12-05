#pragma once

#include "rubblesim/rendering/Image.h"

namespace rubblesim {

// A picture uploaded to the GPU (P7.2), sampled by the lit shader. Nearest
// filtering: each texel stays a crisp square when magnified, which is the
// pixel-art look (smooth filtering would blur it). Move-only, like Mesh:
// it owns an OpenGL name. Needs a current context.
class Texture {
public:
  explicit Texture(const Image &image);
  ~Texture();
  Texture(const Texture &) = delete;
  Texture &operator=(const Texture &) = delete;
  Texture(Texture &&other) noexcept;
  Texture &operator=(Texture &&other) noexcept;

  // Makes it the texture that texture unit 0 samples.
  void bind() const;

private:
  unsigned int name = 0;
};

} // namespace rubblesim
