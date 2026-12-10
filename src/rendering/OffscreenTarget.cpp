#include "rubblesim/rendering/OffscreenTarget.h"

#include <glad/gl.h>

#include <utility>

namespace rubblesim {

OffscreenTarget::OffscreenTarget(int width, int height, Kind kind)
    : w(width), h(height) {
  glGenFramebuffers(1, &framebuffer);
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
  glGenRenderbuffers(1, &colour);
  glBindRenderbuffer(GL_RENDERBUFFER, colour);
  glRenderbufferStorage(GL_RENDERBUFFER,
                        kind == Kind::Ids ? GL_R32UI : GL_RGBA8, width, height);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                            GL_RENDERBUFFER, colour);
  glGenRenderbuffers(1, &depth);
  glBindRenderbuffer(GL_RENDERBUFFER, depth);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                            GL_RENDERBUFFER, depth);
}

OffscreenTarget::~OffscreenTarget() {
  if (framebuffer != 0) {
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteRenderbuffers(1, &colour);
    glDeleteRenderbuffers(1, &depth);
  }
}

OffscreenTarget::OffscreenTarget(OffscreenTarget &&other) noexcept
    : framebuffer(std::exchange(other.framebuffer, 0)),
      colour(std::exchange(other.colour, 0)),
      depth(std::exchange(other.depth, 0)), w(other.w), h(other.h) {}

void OffscreenTarget::bind() const {
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
}

} // namespace rubblesim
