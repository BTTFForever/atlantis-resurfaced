# Depth buffer

The console has none. The game sorts whole triangles by one distance each and draws from far to near. Two parts that overlap can then
come out in the wrong order, and change order from one picture to the next: Milo's hair sinking into his forehead, a golden letter
standing in front of the bookcase it lies on.

| Option | Gain | Cost |
|---|---|---|
| A. The game's order only | exactly the console's picture | the faults above |
| B. **The game's order, corrected by a depth buffer (built)** | parts are hidden where something is really nearer, for every pixel | needs care for shadows, marks on walls, see-through things, icons |
| C. Depth buffer only, no sorting | simplest | see-through things and shapes in one plane go wrong |

Recommended: B, on by default. `depth = original` in settings.ini (or `ATLANTIS_DEPTH=original`) goes back to A; `ATLANTIS_DEPTH=show`
draws the buffer itself, near white and far black.

How it works (`src/render/reader.cpp`, `Reader::face`):

- Everything is still drawn in the game's order. A shape marked `Deep` is left out where something already drawn is clearly nearer.
- Stored is 1 / distance, in 32-bit floating point, so far things keep their precision.
- Shapes in the same plane: the later one wins, by a hair (3e-7 of the distance for each shape drawn). Shadows and marks on walls stay.
- The game's own offsets ("bias", in its sorting) become `push`, a distance added to the shape's own.
- See-through shapes are tested, but never stored: what is behind them stays visible.
- Sky, 2D and text have no depth.
- Icons and the figures of the menus (`Front`) have a range of their own, 65536 times as near: always before the world, yet in order
  within themselves. Their push is far larger than their distance; a formula that allows for this is needed, or they vanish.

Checked on the USA disc: all levels and menus against the old order, Vulkan's own checks on, no problems; the graphics card needs
0.30 to 0.41 ms for a picture instead of 0.23 to 0.35.
