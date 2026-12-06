# Phase 9 quiz: sensor and map export

Answers are model answers; write your own under "You:" and mark it
confident or shaky.

## P9.1 Offscreen framebuffer

**Q9.1a** Why does the sensor have its own camera and framebuffer instead
of saving the window?

> A sensor is fixed like a mounted camera, with a set resolution; the
> window moves with the user and changes size. Exports must be the same
> whatever the window shows.

You:

**Q9.1b** Walk a world point to a pixel.

> view × point (camera frame) → projection (clip space) → divide by w
> (NDC −1..1) → x = (ndc.x+1)/2·width, y = (1−ndc.y)/2·height.

You:

**Q9.1c** Why (1 − ndc.y) and not (ndc.y + 1)?

> NDC y points up; image rows count down from the top, so y is flipped.

You:

**Q9.1d** Why doesn't the sensor image show the grid, debug lines or pixel
look?

> Those are drawing aids for people; a sensor sees the scene. The check
> confirms its image is identical with them on or off.

You:

**Q9.1e** *Interview:* How would you mount this camera on the robot
instead?

> Build its position and look-at from the robot's transform each frame
> (position = robot × mount offset, look-at along its forward axis); the
> rest of the pipeline is unchanged.

You:

## P9.2 RGB export

**Q9.2a** Why must exported images be flipped?

> glReadPixels returns rows bottom-first (OpenGL's origin is bottom-left);
> PNG and screens store the top row first.

You:

**Q9.2b** Which row of OpenGL's data becomes the file's row y?

> Row height − 1 − y. Columns don't change.

You:

**Q9.2c** What does GL_PACK_ALIGNMENT 1 do?

> Stops OpenGL padding each returned row to a multiple of 4 bytes, so rows
> are tightly packed (matters for RGB at widths not divisible by 4).

You:

**Q9.2d** How do the tests prove the PNG is the right way up?

> The unit test labels each pixel with its source row and checks where it
> lands; the picture check compares the PNG with the PPM byte for byte and
> checks the dark background is at the top and the floor at the bottom.

You:
