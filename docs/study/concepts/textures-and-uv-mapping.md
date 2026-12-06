# Textures and UV mapping: pictures on 3D shapes

Used by: P7.2 (textures), P7.3 to P7.9 (the art, the room, the robot, the
pixel look). Builds on [lighting.md](lighting.md) and
[transforms-and-matrices.md](transforms-and-matrices.md).

## The problem

Until now every object was one flat colour, shaded by the light. A crate
should look like wooden planks, a soccer ball like black and white patches.
Modelling every plank as geometry would cost thousands of triangles. Instead,
paint a **picture** (a **texture**) onto a few triangles: the GPU looks up a
colour from the picture for every pixel it draws.

## Texture coordinates (UVs)

Each vertex gets, besides its position and normal, a 2D **texture
coordinate**: where in the picture this corner is. They're written (u, v) or
(s, t), from 0 to 1 across and down the picture whatever its size in pixels.
The GPU interpolates them across the triangle like any other vertex value, so
each pixel of the triangle knows where to read the picture.

Choosing those coordinates is **UV mapping** ("unwrapping"): deciding how the
surface is flattened onto the picture. For our three shapes it's done in code:

| Shape | Layout in the picture |
| --- | --- |
| Box | a 3 × 2 grid: front, right, back / left, top, bottom; each face upright as seen from outside |
| Cylinder | top half wraps round the side once; bottom half: top cap (left square), bottom cap (right square) |
| Sphere | the whole picture, like a world map: across = longitude, down = latitude (the **equirectangular** projection) |

A layout like the box's grid is a **texture atlas**: several pieces in one
picture, so one texture serves the whole object.

**Seams.** Where the unwrapped surface is cut, the same point needs two
texture coordinates: a cylinder's side starts at u = 0 and ends at u = 1 at
the same place. A vertex has one coordinate, so the vertices along the seam
are **duplicated** (same position and normal, different u). A sphere's last
slice repeats its first for the same reason.

**Distortion.** A world map stretches the poles (one row of the picture
squeezed into a point). Fine for balls; a soccer ball's texture is drawn
already distorted so it looks right wrapped.

## Upright and readable

Getting a face's picture the right way round matters (a smiley face upside
down is a bug anyone sees). For a box face with outward normal **n**:

- "up" in the picture is +Y for side faces; for the top it's the far side
  (−Z), for the bottom the near side (+Z);
- "right" in the picture, seen from outside, is **up × n** (cross product):
  for the front (+Z) that's +X, for the right face (+X) it's −Z.

Then u = position · right + 0.5 and v = 0.5 − position · up (v counts down).

## Images and rows

A PNG stores pixels row by row **from the top**; OpenGL calls its first row
t = 0, at the "bottom" of its coordinate system. Many tutorials flip images
on load. RubbleSim instead counts t from the top everywhere (MeshData.h says
so), so images go to the GPU as they are. Either works; mixing them is the
classic "textures upside down" bug.

We load images with **stb_image** and write them with **stb_image_write**:
public-domain, single-header C libraries. One `.cpp` defines
`STB_IMAGE_IMPLEMENTATION` to compile their code; every other file only sees
declarations.

## Sampling and filtering

When a texel (texture pixel) covers more than one screen pixel, the GPU must
decide each pixel's colour:

| Filter | Result |
| --- | --- |
| **Nearest** | the closest texel's colour: crisp squares, the pixel-art look |
| **Linear** | a blend of the 4 nearest texels: smooth, blurs pixel art |
| **Mipmaps** | smaller pre-shrunk copies for distant objects, to stop shimmering |

RubbleSim uses nearest (P7.9 makes the whole frame pixelated anyway). **Wrap
mode** decides what happens past the edges: clamp (repeat the edge texel) or
repeat (tile). Atlases use clamp, so a face never borrows its neighbour's
pixels.

## In the shader

```glsl
vec4 texel = texture(albedo, textureCoord);   // look up the picture
if (texel.a < 0.5) discard;                    // clear pixels are holes
surface = texel.rgb * objectColor;             // a tint (white = none)
colour = surface * (ambient + diffuse * lambert);
```

The texture gives the surface colour ("albedo"); lighting still shades it.
`discard` makes cut-out shapes (a sprite's transparent background) leave no
pixel and no depth. The tint lets one texture come in many colours (the toy
blocks in P7.4).

## Repeating textures in world space (P7.6)

A floor 8 m across with one plank picture stretched over it would have
planks 8 m long. Instead the picture should **repeat** every metre whatever
the floor's size. Two ways:

- Scale the UVs per object (the floor's UVs go 0..8 instead of 0..1). Needs
  each mesh's UVs to know its object's size.
- **World-space UVs** (used here): the fragment shader ignores the mesh's
  UVs and uses the pixel's world position divided by the tile size, on the
  plane the surface faces most (x and z for the floor; x and y or z and y
  for walls). This is a simple form of **triplanar mapping** (which blends
  all three planes for curved surfaces). The texture's wrap mode must be
  **repeat**, so coordinates beyond 0..1 tile.

Floors, walls and terrain in games use this all the time: textures stay the
same size on every surface, with no per-object UV work.

## Decals

Pictures on walls and the rug are **decals**: flat textured squares placed
just off a surface (5 mm here, so they don't flicker against it: two
surfaces at the same depth make **z-fighting**, the depth test picking one
or the other per pixel at random). They're drawn only, not simulated.

## Render targets and the pixel look (P7.9)

Normally the GPU draws straight into the window. It can also draw into a
**framebuffer object** (FBO) of our own: a colour image (here a texture)
plus a depth buffer, any size we like. This is called **render to
texture**, and it's how games do post-processing, shadows, mirrors and
split screens.

The pixel look uses it in two passes:

1. **Draw small.** Bind our FBO, 240 rows tall and as wide as keeps the
   window's shape (427 × 240 for a 1280 × 720 window), and draw the whole
   scene into it exactly as before.
2. **Scale up crisply.** Copy it to the window with `glBlitFramebuffer`,
   stretched to fill it, using **nearest** filtering: each small pixel
   becomes a solid block (3 × 3 window pixels here). With linear filtering
   the blocks would blur into each other.

Why not just use pixel-art textures? On their own they get resampled at
any size and angle, so a far crate's texels shrink to slivers while a near
one's grow to big blocks, and every edge of the 3D shapes is smooth. Drawing
the whole picture at a low resolution gives **one pixel size for
everything**: shapes, textures and edges all share the same grid, which is
what makes 3D look like a sprite game.

The control panel is drawn **after** the scale-up, at full resolution, so
its text stays readable. The low-resolution FBO is made once and remade only
when the window's size changes.

## Reading pixels back, and which way is up (P9.2)

`glReadPixels` copies a framebuffer into memory. OpenGL counts rows from
the **bottom** (its origin is the bottom-left corner, like maths graphs);
image files and screens count from the **top**. Saved as read, every
export would be upside down.

So the rows are reversed: the file's row y is OpenGL's row
(height − 1 − y). Columns are left alone (both count left to right).
`fromBottomUpRows` does this once, and everything downstream (PNG, PPM,
later depth and ID images) gets top-row-first data.

Two other details of reading back:

- `glPixelStorei(GL_PACK_ALIGNMENT, 1)`: by default OpenGL pads each row
  to a multiple of 4 bytes; RGBA rows already are, RGB rows of odd widths
  aren't.
- RGBA, not BGRA: a planted BGRA read swapped red and blue (the red crate
  came out blue).

## How to say it in an interview

- **Graphics:** "Per-vertex UVs generated in code: a 3 × 2 atlas for boxes
  with faces upright from outside, a wrapped side plus two cap squares for
  cylinders, equirectangular for spheres; seam vertices duplicated. Nearest
  filtering and clamped edges for crisp pixel art; alpha-tested cut-outs."
- **Games:** "One texture per object via an atlas means one bind per object;
  tinting by vertex or uniform colour reuses a texture for variants."
- **C++/systems:** "stb_image compiled in one translation unit; its malloc'd
  buffer owned by a `unique_ptr` with `stbi_image_free` as the deleter; the
  `Image` type has no OpenGL so loading and layouts are unit tested."
