#include "rubblesim/rendering/Screenshot.h"

#include "rubblesim/rendering/Image.h"

#include <glad/gl.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iostream>

namespace rubblesim {

// Saves RGB pixels as a binary PPM: a short text header, then the raw bytes.
// OpenGL's first row is the bottom of the picture and PPM's is the top, so the
// rows are written in reverse.
bool writePpm(const std::filesystem::path &path, int width, int height,
              const std::vector<char> &pixels) {
  std::ofstream file(path, std::ios::binary);
  file << "P6\n" << width << " " << height << "\n255\n";
  const std::streamsize rowBytes = static_cast<std::streamsize>(width) * 3;
  for (int row = height - 1; row >= 0; --row) {
    file.write(pixels.data() + row * rowBytes, rowBytes);
  }
  file.close();
  return !file.fail();
}

bool saveFrame(Renderer &renderer, const std::vector<DrawItem> &items,
               const DebugLines &lines, const Camera &camera,
               const std::filesystem::path &path,
               const std::function<void()> &overlay, double *drawSeconds) {
  constexpr int width = 1280;
  constexpr int height = 720;

  // Draw into our own offscreen buffers. A hidden window's own buffer is not
  // reliable: its pixels are undefined and its size can be wrong.
  unsigned int framebuffer = 0;
  unsigned int colorBuffer = 0;
  unsigned int depthBuffer = 0;
  glGenFramebuffers(1, &framebuffer);
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);

  glGenRenderbuffers(1, &colorBuffer);
  glBindRenderbuffer(GL_RENDERBUFFER, colorBuffer);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, width, height);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                            GL_RENDERBUFFER, colorBuffer);

  glGenRenderbuffers(1, &depthBuffer);
  glBindRenderbuffer(GL_RENDERBUFFER, depthBuffer);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                            GL_RENDERBUFFER, depthBuffer);

  // An incomplete framebuffer makes the draw calls fail, which glGetError
  // reports below.
  const auto start = std::chrono::steady_clock::now();
  renderer.draw(items, lines, camera, width, height);
  if (overlay) {
    overlay();
  }

  std::vector<char> pixels(static_cast<std::size_t>(width) * height * 3);
  // Rows are tightly packed, not padded to a multiple of 4 bytes.
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
  // Reading the pixels waits for the GPU, so this is the whole frame's
  // drawing, as a benchmark's drawn frame measures it (P10.4).
  if (drawSeconds != nullptr) {
    *drawSeconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start)
            .count();
  }

  const GLenum error = glGetError();
  if (error != GL_NO_ERROR) {
    std::cerr << "OpenGL error while drawing: " << error << "\n";
  }
  glDeleteFramebuffers(1, &framebuffer);
  glDeleteRenderbuffers(1, &colorBuffer);
  glDeleteRenderbuffers(1, &depthBuffer);

  // .png for picture sequences (P10.3): a tenth of the size; else PPM.
  bool saved = false;
  if (path.extension() == ".png") {
    Image image(width, height, {0, 0, 0, 255});
    for (int y = 0; y < height; ++y) {
      const std::size_t row = static_cast<std::size_t>(height - 1 - y);
      for (int x = 0; x < width; ++x) {
        const std::size_t at = (row * width + static_cast<std::size_t>(x)) * 3;
        image.setPixel(x, y,
                       {static_cast<std::uint8_t>(pixels[at]),
                        static_cast<std::uint8_t>(pixels[at + 1]),
                        static_cast<std::uint8_t>(pixels[at + 2]), 255});
      }
    }
    try {
      savePng(image, path);
      saved = true;
    } catch (const ImageError &) {
    }
  } else {
    saved = writePpm(path, width, height, pixels);
  }
  if (!saved) {
    std::cerr << "Cannot write screenshot: " << path << "\n";
  }

  return error == GL_NO_ERROR && saved;
}

} // namespace rubblesim
