# Depth images

Used in: P9.3 (depth export); P9.4–P9.11 build on the same readback.

## The problem

A robot's depth camera reports, for every pixel, **how far away** the
surface is. We draw the scene on the GPU, which already works out depth for
every pixel (that's how it hides what's behind). Can we just save it? Not
directly: the GPU doesn't store metres.

## What the depth buffer holds

While drawing, the GPU keeps a **depth buffer**: one number per pixel, the
depth of the nearest surface so far. It isn't distance. After the
perspective projection (camera-and-projection.md), depth is

```text
ndc_z = (f + n) / (f − n) − 2 f n / ((f − n) · d)     d = distance in front
stored = (ndc_z + 1) / 2                               0 at near, 1 at far
```

It's a function of **1 / d**: most of the 0-to-1 range is spent close to
the camera, where precision matters most for hiding surfaces. With near
0.1 m and far 30 m, half the buffer is used up by the first 0.2 m, and 1 m
is already 90% of the way through.

## Linearizing: back to metres

Solve that for d:

```text
ndc_z = 2 · stored − 1
d     = 2 n f / (f + n − ndc_z (f − n))
```

Check the ends: stored 0 gives n, stored 1 gives f. The test projects
points at known distances with our own projection matrix and confirms the
formula returns the distances.

**Along the axis, not the ray.** d is the distance along the camera's
viewing direction (its z), not the length of the ray to the pixel. A wall
facing the camera has the same depth in every pixel, the way depth
cameras (Kinect, RealSense) report it. A **range image** would use the ray
length instead; converting is one division by the cosine of the angle
between the ray and the axis.

**Nothing hit.** Where nothing was drawn the buffer stays at its cleared
value, 1 (= far). Depth cameras report "no return" as **0**, so we do too,
rather than pretending something sits at the far plane.

## Saving it

- **Millimetres in 16 bits**: 0 to 65,535 mm (65.5 m), 1 mm steps; the
  standard format of depth cameras and datasets.
- **16-bit PGM** ("P5", maxval 65535): a tiny header and raw values, two
  bytes each, **high byte first** (big-endian, as the PGM standard says).
  Numpy and OpenCV read it. We use PGM because stb_image_write can't write
  16-bit PNG.
- **A preview PNG** for people: 8 bits can't hold millimetres, so it maps
  the nearest thing in the image → white, the furthest → dark grey,
  nothing → black. It stretches to the image's own range: my first version
  used the sensor's near and far planes, and since far (24 m) is well
  beyond the scene, everything came out the same pale grey. Useful to look
  at, useless to measure from.

## How we know it's right

The check casts the ray through each pixel's centre in Python, intersects
it with the test scene's boxes and floor by hand, and compares: 287
pixels, worst error 0.53 mm (just the rounding to whole millimetres). It
also revealed that the drawn floor sits 1 cm below y = 0 (deliberately,
under the grid), which the exported depth faithfully shows.

## Object-ID masks (P9.4)

A **segmentation mask** says, for every pixel, which object it shows:
the training data of robot perception ("which pixels are the crate?").

Rendering one is a second pass over the same geometry, but instead of a
colour each object writes **its number**:

- **An integer colour buffer** (`GL_R32UI`): one unsigned 32-bit integer
  per pixel. Integer buffers can't blend, filter or antialias, so an edge
  pixel holds one object's number or the other's, never a mixture. In an
  8-bit colour image, an edge between object 3 and object 5 could average
  to "4", an object that isn't there.
- **A flat varying** in the shader: `flat out uint objectId`. Normal
  outputs are interpolated across the triangle; integers can't be, so
  `flat` takes the value from one corner, unchanged.
- **An integer attribute**: `glVertexAttribIPointer` (with the I). The
  ordinary `glVertexAttribPointer` converts to float on the way, and the
  shader would read the float's bits as a nonsense integer.
- **id + 1**: 0 is kept for "nothing here", so the floor (object 0) is 1.
- **Same batches, same depth test** as the colour pass, and the same
  cut-out holes in textures, so the mask lines up with the colour image
  pixel for pixel.

Saved as a 16-bit PGM (exact numbers) and a preview where each object
gets its own colour, spaced round the colour wheel by the golden ratio so
neighbouring numbers look different.

## Storing exact values as 16-bit PNG (P9.9)

The export layout keeps depth and ids as **16-bit greyscale PNGs**, the
format depth datasets use. Each pixel is still an exact number from 0 to
65535; nothing is lost. PNG is a lossless format: unlike JPEG, it never
changes a value to make the file smaller.

A PNG file is a fixed 8-byte signature followed by **chunks**. Each chunk
holds:

- its length;
- a four-letter type;
- the data;
- a **CRC-32**, a checksum that lets a reader detect damage.

We write three chunks:

1. **IHDR** holds the width, the height, the bit depth (16) and the
   colour type (0, meaning greyscale).
2. **IDAT** holds the pixels, compressed with zlib (the same compression
   zip files use).
3. **IEND** marks the end of the file.

Each 16-bit value is written high byte first ("big-endian"), as the PNG
format requires.

Before compressing, every row starts with a **filter** byte, which says
how that row is stored. We use filter 2, "up": each byte is stored as
its difference from the byte directly above it. Neighbouring rows of a
depth image are nearly the same, so most of these differences are small
numbers, and small numbers compress very well. For the blocked doorway
at 640 × 480:

- a depth frame takes 19 KB as a 16-bit PNG;
- the same frame takes 614 KB as an uncompressed PGM.

That is about 30 times smaller, with exactly the same values.

stb_image_write, the library we already use for PNGs, can only write
8-bit PNGs, so we write the chunks ourselves. The zlib compression comes
from stb's compressor, and we wrote our own CRC-32. We test the result
by reading it back with stb_image, which must give every value exactly.

## How to say it in an interview

> "The depth buffer stores a nonlinear function of 1/z, so I read it back
> as floats, map it to NDC, and invert the projection: z = 2nf / (f + n −
> ndc(f − n)). That's depth along the optical axis, which is what depth
> cameras report; range along the ray differs by the cosine of the angle.
> I save millimetres as a 16-bit big-endian PGM with 0 for no return, plus
> an 8-bit preview, and I validated it against analytic ray casts to under
> a millimetre."
