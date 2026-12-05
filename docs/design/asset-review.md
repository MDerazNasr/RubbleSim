# Sprite review (2026-12-05)

Source: `~/Downloads/Sprites.zip` (15 images and one nested tileset zip),
reviewed by Claude. The picture of every crop with its verdict is
`.herdr/output/asset-review.png` (not committed: it contains third-party
art; see "Licences" below).

## How each object passes the quality check

The simulation is 3D, so a sprite only works if it gives enough to texture
a 3D shape the physics can simulate:

- **Ball (sphere):** one clear view is enough: a ball looks the same from
  every side, so its pattern can be wrapped on a sphere (the soccer ball has
  a ready-made wrap-around texture).
- **Cylinder:** a side view (staves, hoops) and a top view (lid).
- **Box:** a front face plus a top or side face; plain sides can be drawn in
  the same style.
- **Rejected** when: the physics has no matching shape (cones, pyramids,
  tables with legs), it's too small or thin to matter when pushed (bottles,
  mugs), it isn't a solid object (the glowing orbs), it's too big (the bar
  counter), or it nearly duplicates a better one (keep the one with the most
  views).

## Robot

| Source | Use |
| --- | --- |
| Sheet 10 (dark robot): 4 idle frames, 4 walk frames, 4 angles (front 3/4, side, turned) | The robot's design: dark grey blocky body, cyan visor, amber grille and lights, claw hands, antenna. Built as a low-poly 3D model (head, torso, arms, legs) with faces textured from the sprite. Walk cycle from the walk row. The checkerboard behind it is baked into the image and has to be keyed out. |
| Sheet 13, "Moving objects" and "Dragging objects" rows (8 frames each) | Motion reference only (it's a person, not the robot): **push** = lean forward, arms out to the blade, short steps; **pull / reverse** = lean back, arms extended. |

## Room

The 2D!PIXX indoor tileset (CC BY 4.0, attribution required): plank floor,
patterned rug, dark wall panels, large window, door, small window, cabinet
with plant, bookshelf, drawers, painting, clock. A cosy cabin room: plank
floor, dark walls with the window and door, furniture standing against the
walls as fixed decor, the rug in the middle. Its smooth style differs from
the pixel-art objects; rendering the whole scene at low resolution and
scaling it up (the planned retro look) makes them match.

## Objects that pass (14 kinds)

| # | Object | Shape | Source | Real size, mass | Behaviour it shows |
| --- | --- | --- | --- | --- | --- |
| 1 | Soccer ball | sphere | 02 + wrap texture 05 + rotation sheet 09 | 22 cm, 0.43 kg | rolls far |
| 2 | Basketball | sphere | 02 | 24 cm, 0.62 kg | rolls, bounces |
| 3 | Tennis ball | sphere | 02 | 6.7 cm, 0.06 kg | tiny, scatters |
| 4 | Beach ball | sphere | 11 (the cleaner of two) | 40 cm, 0.1 kg | big and light: pushed easily |
| 5 | Billiard 8-ball | sphere | 02 | 5.7 cm, 0.17 kg | small and dense |
| 6 | Baseball | sphere | 02 | 7.4 cm, 0.15 kg | small, rolls |
| 7 | Rubber ball | sphere | 08 (red sphere, 5 shadings) | 15 cm, 0.3 kg | bouncy |
| 8 | Barrel | cylinder | 03: lying, upright, top (3 views) | 60 cm × 90 cm, 15 kg | stands, tips, rolls on its side |
| 9 | Metal drum | cylinder | 08 (orange cylinder, 5 shadings) | 35 cm × 50 cm, 8 kg | rolls on its side |
| 10 | Wooden crate | box | 03: front and open 3/4 | 50 cm cube, 6 kg | slides, stacks |
| 11 | Drawer box | box | 03 | 50 × 60 × 40 cm, 12 kg | heavy, slides |
| 12 | Bench | long box | 03 | 120 × 40 × 30 cm, 9 kg | long: turns when pushed off-centre |
| 13 | Toy block | box | 01: front, side, squashed; 9 colours | 25 cm cube, 0.4 kg | light, tumbles; colour picked at random |
| 14 | Ice cube | box | 08 (blue cube, 5 shadings) | 30 cm cube, 25 kg | heavy, slippery (low friction) |

## Rejected

| Sprite | Why |
| --- | --- |
| Cones, pyramids (08) | No matching collision shape in either engine (would need mesh collision) |
| Tables (03, 06, 14) | Legs: not a solid shape; mostly one view. Could be fixed room decor later |
| Keg (03) | Near duplicate of the barrel, fewer views |
| Second beach ball (02), red rubber ball (12) | Duplicates; the kept ones are cleaner |
| Stool (03) | Legs, one view |
| Bottles, mugs, candles (03) | Too small and thin to matter when pushed |
| Bookshelves, bar counter (03) | Too big to push; the shelves could be decor |
| Glowing orbs (07) | An effect, not a solid object |
| Grey cube renders (04) | Plain cube, no detail; only useful as a rotation reference |

## Licences (needs the learner's answer)

| Sprite | What it shows | Status |
| --- | --- | --- |
| 15 (2D!PIXX tileset) | licence file included | **CC BY 4.0**: free to use with credit |
| 02 (balls), 12 (red ball) | Adobe Stock / Shutterstock **watermarks** | not usable as is: redraw in the same style |
| 01, 03, 05, 06, 07, 08, 09, 10, 11, 13, 14 | no licence information | usable only if you have the rights; otherwise redraw |

## Each run, a different combination

Every run picks a new random combination: how many objects, which kinds,
colours and where they start. The seed is printed and recorded, so any run
can be repeated exactly (`--seed`) and replays stay exact (Phase 6).
