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

## P9.3 Depth export `[core]`

**Q9.3a** *Interview:* Why can't you save the depth buffer as distances
directly?

> It holds a nonlinear function of 1/distance mapped to 0..1 (most
> precision near the camera), not metres.

You:

**Q9.3b** Write the linearization.

> ndc = 2·stored − 1; d = 2nf / (f + n − ndc·(f − n)). Stored 0 → n,
> stored 1 → f.

You:

**Q9.3c** With near 0.1 m and far 30 m, how far away is a stored value of
0.5?

> 2·0.1·30 / 30.1 ≈ 0.2 m: half the buffer covers the first 20 cm.

You:

**Q9.3d** Depth along the axis or along the ray, and why does it matter?

> Along the axis (camera z), like depth cameras: a facing wall is uniform.
> Range along the ray = depth / cos(angle off axis).

You:

**Q9.3e** Why 0 for the background?

> Nothing was hit; depth cameras use 0 for "no return". Writing far would
> invent a surface.

You:

**Q9.3f** Why 16-bit PGM and big-endian?

> Millimetres up to 65.5 m need 16 bits; stb_image_write can't write
> 16-bit PNG; PGM's standard byte order for maxval > 255 is high byte
> first.

You:

**Q9.3g** How was the export validated without trusting the renderer?

> Analytic ray casts in Python through each pixel centre against the
> known boxes and floor; 287 pixels agree to 0.53 mm (rounding).

You:

## P9.4 Object ID mask

**Q9.4a** *Interview:* Why render IDs into an integer target rather than
an 8-bit colour image?

> Integer targets aren't blended, filtered or antialiased, so edge pixels
> hold one real id; colour images can average two ids into a third.

You:

**Q9.4b** What does `flat` do on an integer varying, and why is it
required?

> Uses one corner's value for the whole triangle instead of interpolating;
> integers can't be interpolated, so GLSL requires flat.

You:

**Q9.4c** Why glVertexAttribIPointer, not glVertexAttribPointer?

> The plain version converts the data to floats; the shader's uint would
> read a float's bit pattern. The I version passes integers unchanged.

You:

**Q9.4d** Why store id + 1?

> So 0 can mean "nothing here" (background) while the floor, object 0,
> is 1.

You:

**Q9.4e** How does the test show the mask lines up with the colour image?

> Every red pixel in the colour image holds the red crate's id and every
> blue pixel the blue crate's: 0 mismatches; and all values are real ids.

You:

## P9.5 Occupancy export

**Q9.5a** Why does the occupancy export need no OpenGL?

> The grid is computed in the core from object bounds; turning it into
> an image is a loop over cells, so it works headless.

You:

**Q9.5b** What else does a tool need besides the PNG to use the map?

> The cell size, the position of the grid's corner, which way rows run,
> and the colour legend: the metadata (P9.8).

You:

**Q9.5c** How does the check know the PNG is right?

> Its colour counts equal the shares the run prints, the dividing wall
> shows as occupied across the middle (orientation), and the cleared
> doorway has no occupied cells.

You:

## P9.6 Contact heatmap

**Q9.6a** What does each cell add up, and in what unit?

> The normal impulses of contacts whose point lies over it, every step:
> newton-seconds (force × time), so the total is force summed over time.

You:

**Q9.6b** Why a logarithmic colour scale?

> Totals span thousands of times; linear would show only the hottest
> cell. Log makes a thousandth of the maximum still visible.

You:

**Q9.6c** Why is the narrow path's hottest cell so much hotter than the
doorway's?

> The pile jammed between walls while the kinematic blade kept pushing:
> large impulses every step for seconds.

You:

**Q9.6d** *Interview:* How would you use this heatmap in robotics?

> To find where the robot exerts force or where clutter jams (risk of
> damage or getting stuck), to compare strategies, or as a cost map for
> planning around hard-to-move areas.

You:

## P9.7 Pose and contact JSON

**Q9.7a** How do exports differ from recordings?

> Recordings store inputs and replay them through our simulator; exports
> store the resulting state for tools that don't run it.

You:

**Q9.7b** Why is 0.1 written as 0.10000000149011612?

> It's the float 0.1F's exact value as a double, written in the shortest
> form that reads back to it; rounding would make identical runs' files
> differ only by formatting choices and lose exactness.

You:

**Q9.7c** Which quaternion component order does the file use, and how is
it made unambiguous?

> Named fields w, x, y, z: no guessing between w-first and w-last
> conventions.

You:

**Q9.7d** What does the check verify about the run's JSON?

> Ids 0..n-1 in order, unit quaternions, positions inside their boxes,
> the robot is kinematic, contacts name real objects lower-first with unit
> normals and non-negative impulses, and two runs give identical bytes.

You:

## P9.8 Metadata

**Q9.8a** Name the scope's metadata fields.

> scenario_name, scenario_seed, object_count, object_types,
> robot_tool_type, simulation_dt, frame_count, camera_params,
> benchmark_enabled, exported_outputs.

You:

**Q9.8b** *Interview:* Derive fy from a 60° vertical field of view and a
480-pixel-tall image.

> fy = (480 / 2) / tan(30°) = 240 / 0.577 ≈ 415.7 pixels.

You:

**Q9.8c** Back-project a depth pixel (u, v, d) into the camera frame.

> X = (u − cx)·d / fx, Y = (cy − v)·d / fy, Z = d (with rows counting
> down).

You:

**Q9.8d** What else does the metadata record beyond the scope's list, and
why?

> The floor grid's cell size, origin and colour legend, and the units of
> depth, ids and the heatmap: without them the images can't be turned
> back into metres and labels.

You:

**Q9.8e** How does the check prove the camera parameters are right?

> It projects each moving object's centre from poses.json with the
> metadata's camera and intrinsics, and finds that object's id in the
> mask at that pixel for at least 80% of objects (21 of 23).

You:

**Q9.8f** Why were the contact JSON's field names changed in this task?

> The scope's metadata section also lists contact JSON names (frame_id,
> contact_pairs, contact_position, contact_normal, contact_strength_proxy);
> P9.7 had used shorter names, so they were aligned to the schema.

You:

## P9.9 Output layout

**Q9.9a** What does `--export-frame 0 --export-frame 300` produce, and
where?

> A new folder `output/scenario_NNNN/` (the first unused number) with
> metadata.json, replay.json, benchmark.csv and, for ticks 0 and 300,
> `frames/<kind>/frame_0000` and `frame_0300` files for rgb, depth,
> object_id, occupancy, contact_heatmap, poses and contacts.

You:

**Q9.9b** Why is a frame's number the world's tick?

> It's the same number as `frame_id` in the JSON, so file names and
> contents always agree, and any tick can be exported again from the
> replay.

You:

**Q9.9c** *Interview:* Why store depth as a 16-bit PNG, and how did
you write one when the library couldn't?

> 16-bit greyscale PNG is lossless, holds exact millimetres (0 to 65535)
> and is the format depth datasets use; it's about 30 times smaller than
> the raw PGM here. stb only writes 8-bit PNGs, so we wrote the chunks
> ourselves: the signature, IHDR (16-bit, colour type 0), IDAT
> (big-endian rows with the "up" filter, zlib-compressed by stb's
> compressor), IEND, each with a CRC-32. It's tested by reading it back
> with stb_image exactly.

You:

**Q9.9d** Why does the "up" filter make files smaller?

> It stores each byte minus the one above. Neighbouring rows of a depth
> image are similar, so the differences are mostly small, repeated
> values, which deflate compresses well. Nothing is lost: the reader
> adds the row above back.

You:

**Q9.9e** Why are metadata.json's paths patterns relative to the
folder?

> One entry per kind covers every frame (`frames/rgb/frame_{frame:04d}.png`
> with `exported_frames`), and relative paths keep the folder valid when
> it's moved, zipped or shared.

You:

**Q9.9f** *Interview:* How do you know an export is reproducible?

> The check exports twice (scenario_0001 and 0002) and gets
> byte-identical files, then replays the export's own replay.json and
> exports again: every frame file and the replay match byte for byte.
> Frame 300 also matches the single-file options at tick 300.

You:

## P9.10 Sensor view

**Q9.10a** What does overlay 0 show?

> The sensor's frustum in the main view (magenta, with a triangle on the
> picture's top edge and a cross at the look-at point) and a Sensor
> window with the camera, depth, object-ID or contacts view.

You:

**Q9.10b** How are the frustum's corners computed?

> Build the camera's axes (forward to the target, right = forward × up,
> up = right × forward); at distance d the half-height is d·tan(fov/2)
> and the half-width that times width/height; corners are the centre ±
> right·half-width ± up·half-height.

You:

**Q9.10c** How does the unit test check the corners without trusting the
same maths twice?

> It projects the point halfway from the centre to each corner with the
> sensor's projection (P9.1) and checks it lands a quarter of the way
> into the image from that corner.

You:

**Q9.10d** *Interview:* Why does the live view refresh only 10 times a
second, and how would you avoid the cost altogether?

> glReadPixels stalls: the CPU waits for the GPU to finish. Ten pictures
> a second is a realistic sensor rate and keeps the frame rate up. To
> avoid the stall, read into a pixel buffer object and map it a frame or
> two later (asynchronous readback), or show the GPU texture directly
> for the camera mode.

You:

**Q9.10e** How does the check prove the window shows the real outputs?

> The same screenshot run also saves the sensor's exports; the check
> crops the window's picture (the app prints where it drew it) and
> compares a grid of samples with the exported picture, depth preview
> and ID preview, scaled the same way (nearest texel): at least 97%
> match.

You:

## P9.11 Export checks

**Q9.11a** What are the three layers of checks an export goes through?

> Presence (every promised file exists and isn't empty), schema (each
> file's fields exist with the right kinds of values) and consistency
> (files agree: mask ids are objects in the poses, contacts name real
> objects, frame ids match file names, normals and quaternions are unit
> length, impulses are 0 or more).

You:

**Q9.11b** *Interview:* Why check that every mask id appears in the pose
file? What would it catch?

> The mask and the poses come from different code paths (the ID render
> pass and the JSON writer). A mismatch, such as an off-by-one in id + 1
> or a drawn part with the wrong id, would silently mislabel training
> data. Only a cross-file check finds it; planting the off-by-one made
> the export fail its own check.

You:

**Q9.11c** How was the checker itself tested?

> Unit tests feed it the exporters' real output (no false alarms) and
> hand-broken JSON (each problem named). A GPU check damages copies of a
> real export in seven ways and requires each to be found, and planted
> bugs in the checker were all caught.

You:

**Q9.11d** Why aren't the timings in metadata.json?

> Timings change every run; metadata.json must be identical for
> identical exports (P9.9 compares them byte for byte). Times and sizes
> go in export_stats.csv instead.

You:

**Q9.11e** *Interview:* Where does export time go, and what would you do
about it?

> PNG compression: in Release the camera PNG takes 8.8 ms of a ~22 ms
> frame, more than drawing and reading back the sensor (3.9 ms). Options:
> a lower compression level or one fixed filter, writing on a worker
> thread while the simulation continues, or an uncompressed format when
> disk space is cheaper than time.

You:
