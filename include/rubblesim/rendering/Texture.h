#pragma once

#include "rubblesim/rendering/Image.h"

namespace rubblesim {

// A picture uploaded to the GPU (P7.2), sampled by the lit shader. Nearest
// filtering: each texel stays a crisp square when magnified, which is the
// pixel-art look (smooth filtering would blur it). Move-only, like Mesh:
// it owns an OpenGL name. Needs a current context.
class Texture {
public:
  // `repeat`: past its edges the picture tiles (floors, walls); otherwise
  // the edge pixels stretch on (an atlas cell never borrows from the next).
  explicit Texture(const Image &image, bool repeat = false);
  ~Texture();
  Texture(const Texture &) = delete;
  Texture &operator=(const Texture &) = delete;
  Texture(Texture &&other) noexcept;
  Texture &operator=(Texture &&other) noexcept;

  // Makes it the texture that texture unit 0 samples.
  void bind() const;
  // Its OpenGL name, for drawing it in the panel (P7.10).
  unsigned int id() const { return name; }

private:
  unsigned int name = 0;
};

} // namespace rubblesim
