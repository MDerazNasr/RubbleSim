# Video encoding: from a picture sequence to an MP4

*Used in P10.3 (replay video).*

## The problem

A run is 10 seconds of simulation. Drawn at 30 pictures a second, that is
300 pictures of 1280 × 720 pixels, 3 bytes each: about **830 MB** raw. The
MP4 that make_video.sh writes is about **0.5 MB**, roughly 1,700 times
smaller, and it looks the same to the eye. This note explains how.

## Fixed time, not wall-clock time

A video plays at a fixed rate, say 30 pictures a second. The simulation
steps 120 times a second. So one picture is drawn every 120 / 30 = **4
ticks**, whatever the drawing costs. If drawing takes 30 ms or 300 ms per
picture, the video still plays at real speed. This is why the frame rate
must **divide** 120: at 7 a second, pictures would fall 17, 17, 18 … ticks
apart and the motion would stutter.

Compare this with a screen recorder. It captures whatever the window shows,
so slow frames turn into dropped or doubled frames. Drawing offscreen at
fixed ticks gives a perfect video even on a slow machine. Film and game
cinematics are rendered this way ("offline rendering").

## How H.264 makes it small

1. **Colour space (YUV).** It turns RGB into brightness (Y) and two
   colour-difference channels (U, V). Eyes see detail in brightness much
   more than in colour, so **yuv420p** keeps colour at quarter resolution
   (half width, half height). That alone halves the data. Most players
   only accept yuv420p, which is why the script asks for it. It also needs
   an even width and height.
2. **Within a picture (intra).** The picture is cut into blocks. Each
   block is predicted from its neighbours. A DCT-like transform turns
   what is left into frequencies, which are rounded ("quantised"), so fine
   detail costs fewer bits. The rounding is the lossy step.
3. **Between pictures (inter).** Most of a picture is the previous one,
   moved. **Motion vectors** say "this block came from there". Only the
   small leftover difference is stored. **Keyframes (I-frames)** are full
   pictures that you can jump to; P- and B-frames are built from their
   neighbours.
4. **Entropy coding.** Common values get short codes (CABAC).

**CRF** (constant rate factor, 0–51) sets the quality and lets the size
float. 18 looks almost lossless, 23 is the default, and 28 is visibly
softer. We use 20.

**faststart** moves the MP4's index (the "moov atom") to the front of the
file, so a browser can start playing before the file has fully arrived.

## Why PNG pictures in between

Writing the pictures to disk as PNG (about 70 KB each for these scenes,
lossless) keeps the two steps separate. rubblesim knows nothing about
video, and ffmpeg can make an MP4, a GIF or a WebM from the same folder.
The cost is the disk space while it runs and the PNG compression, about
30 ms a picture in the fast build. The alternative is to pipe raw pictures
straight into ffmpeg: faster, with no temporary files, but the two
programs become harder to test and debug apart.

## Interview angles

- **Graphics/engines:** offline rendering at fixed time steps versus
  real-time capture; YUV 4:2:0 and why it is invisible; I/P/B frames.
- **Robotics/simulation:** "how do you make a video of a simulation that
  matches the data exactly?" Draw it from the replay at fixed ticks.
  Picture *i* is tick *i* × stride, and a test proves it pixel for pixel.
- **Systems:** the size arithmetic above, and why the pipeline goes
  through files rather than a pipe.
