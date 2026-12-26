# AGENTS.md

`mandelbrot` is a Mandelbrot set viewer for ANSI terminals. [README.md](README.md) is the specification: read it first, and update it when the behaviour changes.

## Build and test

```
git submodule update --init
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build --output-on-failure -j8
build/src/mandelbrot
```

- Needs CMake 3.28 and a C++23 compiler with `std::format` and `std::jthread`.
- The default build type is Release. Debug builds are very slow to calculate.
- The CMake target is `mandelbrot-ansi`, because `mandelbrot` is the library in the submodule. The executable is called `mandelbrot`.
- On Windows with Visual Studio, build with `--config Release`, and test with `-C Release`.

## Where code goes

| Path | Contents |
|------|----------|
| `src/viewer.*` | Key bindings, mouse handling and drawing |
| `src/status_bar.*`, `src/options.*` | The status bar and the command line |
| `test/viewer_tests.cpp` | Runs the viewer in a window without a terminal |
| `cutty` (submodule) | All reusable terminal code, in `ansi`. See `cutty/doc/ansi.md`. |
| `mandelbrot` (submodule) | Calculation, zooming and colours. Shared with `mandelbrot-qt`, so must not depend on the terminal or on Qt. |

The submodules are separate repositories. Commit and push them before updating the submodule in this repository. `cutty` uses the `calum/ansi` branch, and `mandelbrot` uses `main`.

## Rules

- **Threads:** `view_listener` functions are called on calculation threads. They must only use `window::post()` to do their work on the event loop. Everything else in `viewer` runs on the event loop.
- **Stop before moving:** call `viewer::stop_animation()` before changing the position, fractal or size.
- **Pixels aren't square:** use the functions in `view_coords` to convert between pixels and coordinates. `pixel_aspect` is the height of a pixel divided by its width.
- **Platform-specific code** only belongs in `cutty/src/ansi/terminal_*.cpp`.
- **Colour constants** such as `colour::red` must not be used to initialize globals, because they might not be initialized yet.
- Changes to `mandelbrot` must leave `mandelbrot-qt` working.

## Style

- This repository and `cutty`: clang-format with `BasedOnStyle: Microsoft`, and `snake_case` names.
- `mandelbrot`: clang-format's LLVM style.
- Comments explain why, not what.
- Add a test for each fix or feature.

## Checking changes

The unit tests can't tell if the display looks right, so also run the program in a terminal. Check zooming, dragging, resizing the window, and that the terminal is restored after quitting.
