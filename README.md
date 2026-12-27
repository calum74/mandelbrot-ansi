Claude, I have a fun project for you today.

You are going to implement a Mandelbrot viewer in an ANSI terminal. The viewer, called `mandelbrot`, will display a full screen Mandelbrot set, using exactly the same logic as the neighbouring `../mandelbrot-qt` project.

Items marked **(proposed)** were filled in by Claude during step 0, and need my confirmation. They are collected under [Decisions to confirm](#decisions-to-confirm).

# Project structure

| Path | Purpose |
|------|---------|
| `mandelbrot` (submodule, `main`) | Shared with `mandelbrot-qt`. Does the heavy lifting: calculation, zooming, animation and colouring. |
| `cutty` (submodule, `calum/ansi`) | Contains `cutty/ansi`, a basic ANSI TUI library. All reusable terminal code goes here. |
| This repository | The `mandelbrot` command line tool: options, key bindings, status bar and help. |

`cutty/ansi` already has screen buffers, progress widgets and bitmap drawing, but they are incomplete. Extend it as much as possible, using your judgement, with tests, docs and samples. See `cutty/doc/ansi.md`. It now has resize and mouse wheel events, all of its bitmap styles, and a Windows implementation which hasn't been compiled or tested yet.

`AnimatedRenderer`, the fractal registry and the list of fractals came from `mandelbrot-qt/src`, but don't depend on Qt, so are now in the `mandelbrot` submodule for both viewers to share. `mandelbrot-qt` still needs to be changed to use them.

# Behaviour

`mandelbrot` runs full-screen in the terminal's alternate screen, and restores the terminal on exit. The image fills the window except for the bottom row, which is the status bar. Resizing the window resizes and recalculates the image.

The colour schemes are those of `mandelbrot-qt`, including shading. 24-bit colour is assumed.

## Controls

Letter keys work in upper or lower case **(proposed)**.

| Input | Action |
|-------|--------|
| `Z` | Zoom in at the cursor |
| `X` | Zoom out at the cursor |
| `C`, or click | Start/stop zooming continuously at the cursor |
| Drag | Pan |
| Mouse wheel | Zoom in/out at the cursor |
| `R` | Recolour the palette |
| `E` | Enhance (rescale) the palette to suit the current image |
| `A` | Toggle shading as in `mandelbrot-qt` **(proposed)** |
| `F` | Find the Mandelbrot at the center of the image as in `mandelbrot-qt` **(proposed)** |
| `1` | Mandeldrop |
| `2` | Mandelbrot set |
| `3` | Cubic Mandelbrot |
| `4`-`7` | Mandelbrot of power 4-7 |
| `0` | Go home: reset the position and colour gradient **(proposed)** |
| `H` | Show/hide the help |
| `Q`, `Ctrl+C` | Exit immediately |

As in `mandelbrot-qt`, a click while the image is animating stops the animation, and changing fractal keeps the current position unless the new fractal is from a different family.

The help immediately blanks the display and lists all of the shortcuts. Pressing `H` again returns to the image.

## Status bar

The status bar matches `mandelbrot-qt`, except that it says "Press 'h' for help" instead of the fractal name. From left to right:

1. `Press 'h' for help`
2. `Depth <min>-<max>`
3. `Radius <radius>`
4. While calculating, a smooth progress bar (using partial block characters) and the estimated time remaining, as `mm:ss`. When finished, `Completed in <n> seconds`. Blank while zooming.

If the window is too narrow, drop the sections on the left first **(proposed)**.

## Animation

Zooming uses the animation already in the `mandelbrot` library, which continuous zoom depends on. The display is redrawn as often as the terminal reasonably allows, but a smooth frame rate is not a goal.

## Pixels

By default there are four pixels per character, two across and two down, drawn using quadrant characters. A character only has a foreground and a background colour, so the colours are approximate. The command line can select another format, for example `1x2`, which has less detail but exact colours.

Pixels are rectangular, not square, and the image must have the correct aspect ratio in every format. The shape of a pixel is the shape of a character cell divided by the number of pixels in it. Use the cell size reported by the terminal if there is one, otherwise assume that a cell is twice as tall as it is wide **(proposed)**.

The `mandelbrot` library has a pixel aspect ratio, which defaults to 1 so that `mandelbrot-qt` is unaffected. This applies to calculating, zooming, panning and finding centers.

## Command line

| Option | Meaning |
|--------|---------|
| `--threads <n>` | Number of calculation threads. Default 4, as in `mandelbrot-qt`; 0 for all hardware threads. |
| `--pixels <format>` | Pixels per character, as `<across>x<down>`: `2x2` (default), `2x3`, `2x4` or `braille`, which have approximate colours, or `1x1` or `1x2`, which have less detail but exact colours. `2x3` needs a terminal or font that supports Unicode 13, and `2x4` needs Unicode 16. `braille` is `2x4` pixels drawn as dots, for terminals that don't support `2x4`. |
| `--cell-aspect <ratio>` | Override the height/width ratio of a character cell |
| `--help` | Show the options |

### Wrong colours in VS Code

In VS Code's terminal, `2x3`, `2x4` and `braille` can have black or white artefacts, because VS Code changes the foreground colour to increase the contrast. To prevent this, add this to `settings.json`:

```json
"terminal.integrated.minimumContrastRatio": 1
```

The other formats aren't affected.

## Not supported

Bookmarks, saving and opening images, copy and paste, "Go to...", the colour controls dialog and displaying orbits.

# Platforms

macOS, Linux and Windows. Development is on macOS. Keep the code portable from the start, with platform-specific code confined to `cutty/ansi`, but let me know when I need to move to a Windows machine for testing.

# Building

```
git submodule update --init
cmake -S . -B build
cmake --build build --parallel
build/src/mandelbrot
```

# Steps

Steps 0-6 are done, and ready for review.

Each step ends with a working build and passing tests, for me to review before starting the next.

0. Review this document and clarify it as needed.
1. Implement a `CMakeLists.txt` that builds the project, and a dummy `mandelbrot` executable which is the command line tool. The `mandelbrot` submodule already has a CMake target called `mandelbrot`, so name ours `mandelbrot-ansi` and set its output name to `mandelbrot`. Create an `AGENTS.md` file for me to review.
2. `mandelbrot` displays the Mandelbrot set full screen in the correct aspect ratio, with the status bar. Resizing the window and the `Q` key work.
3. The `H` key toggles the help text.
4. Implement mouse tracking, and the mouse wheel to zoom in and out.
5. Implement the other navigation: `Z`, `X`, `C`, `F`, click, drag, home, and the different fractals `1`-`7`.
6. Implement the other functionality: `R`, `E`, `A` and the command line options.
7. Test on Windows, and fix any problems **(proposed)**.

# Decisions to confirm

1. **Home key.** The original brief used `h` for both help and home. Help keeps `H`, because the status bar advertises it, and home becomes `0`. (`mandelbrot-qt` has no shortcut for home.)
2. **Sharing code.** Moving the Qt-free code into the `mandelbrot` submodule needs a small matching change in `mandelbrot-qt`. The alternative is to copy it, and let the two drift apart.
3. **Pixel aspect ratio.** This is a change to the shared `mandelbrot` library. The alternative is to calculate square pixels and resample them, which wastes calculation or loses detail.
4. **Smaller defaults.** Anything else marked **(proposed)** above.
