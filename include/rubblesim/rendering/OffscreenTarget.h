#pragma once

namespace rubblesim {

// A framebuffer of our own to draw into without showing anything (P8.2):
// a colour and a depth buffer, `width` x `height`. Move-only, like Texture:
// it owns OpenGL names. Needs a current context.
class OffscreenTarget {
public:
  // What each pixel holds: a colour (RGBA, 8 bits each), or one unsigned
  // 32-bit integer (the object-ID mask, P9.4).
  enum class Kind { Colour, Ids };
  OffscreenTarget(int width, int height, Kind kind = Kind::Colour);
  ~OffscreenTarget();
  OffscreenTarget(const OffscreenTarget &) = delete;
  OffscreenTarget &operator=(const OffscreenTarget &) = delete;
  OffscreenTarget(OffscreenTarget &&other) noexcept;
  OffscreenTarget &operator=(OffscreenTarget &&) = delete;

  // Makes it the framebuffer that drawing goes to.
  void bind() const;
  int width() const { return w; }
  int height() const { return h; }

private:
  unsigned int framebuffer = 0;
  unsigned int colour = 0;
  unsigned int depth = 0;
  int w = 0;
  int h = 0;
};

} // namespace rubblesim
