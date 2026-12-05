#include "rubblesim/rendering/Texture.h"

#include <glad/gl.h>

#include <utility>

namespace rubblesim {

Texture::Texture(const Image &image, bool repeat) {
  glGenTextures(1, &name);
  glBindTexture(GL_TEXTURE_2D, name);
  // Rows are 4 bytes a pixel, so any width lines up; say so anyway (the
  // default expects every row to start on 4 bytes).
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  // The image's first row is its top. OpenGL calls the first row t = 0, and
  // our texture coordinates count t from the top (MeshData.h), so it's
  // uploaded as is: no flip.
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image.width, image.height, 0,
               GL_RGBA, GL_UNSIGNED_BYTE, image.rgba.data());
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  // Clamp: a face's cell must not pick up the neighbouring cell's pixels at
  // its edge... except the sphere's seam, which still lands on the same
  // column either side.
  const GLint wrap = repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE;
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
  glBindTexture(GL_TEXTURE_2D, 0);
}

Texture::~Texture() {
  if (name != 0) {
    glDeleteTextures(1, &name);
  }
}

Texture::Texture(Texture &&other) noexcept
    : name(std::exchange(other.name, 0)) {}

Texture &Texture::operator=(Texture &&other) noexcept {
  if (this != &other) {
    if (name != 0) {
      glDeleteTextures(1, &name);
    }
    name = std::exchange(other.name, 0);
  }
  return *this;
}

void Texture::bind() const {
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, name);
}

} // namespace rubblesim
