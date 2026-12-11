<p align="center">
  <img src="docs/assets/logo.svg" width="96" alt="DynamicCubesRenderer logo">
</p>

<h1 align="center">DynamicCubesRenderer</h1>

<p align="center"><em>A software 3D renderer for the terminal, written in C++20.</em></p>

<p align="center"><a href="README.ru.md">Русский</a></p>

<p align="center">
  <a href="#overview">Overview</a> ·
  <a href="#features">Features</a> ·
  <a href="#architecture">Architecture</a> ·
  <a href="#getting-started">Getting Started</a> ·
  <a href="#testing--code-quality">Testing</a>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/C%2B%2B-20-00599C?style=flat-square&logo=cplusplus&logoColor=white" alt="C++20">
  <img src="https://img.shields.io/badge/CMake-3.25%2B-064F8C?style=flat-square&logo=cmake&logoColor=white" alt="CMake 3.25+">
  <img src="https://img.shields.io/badge/Rendering-CPU-4B5563?style=flat-square" alt="CPU rendering">
  <img src="https://img.shields.io/badge/License-MIT-2F6F9F?style=flat-square" alt="MIT license">
</p>

## Overview

DynamicCubesRenderer started as a small program that drew three rotating cubes using ASCII characters. The current version renders triangle meshes on the CPU and uses the terminal as its display.

It implements the main stages of a 3D rendering pipeline, including transformations, frustum clipping, projection, rasterization, depth testing and lighting. Instead of writing pixels to a window, the rasterizer writes characters and colors to a framebuffer. The application then displays that buffer in the terminal.

The renderer uses the C++ standard library and the platform's terminal API. It does not require OpenGL, a graphics engine or a third-party math library. The rendering core can also be used without an interactive terminal, which makes it possible to test and benchmark individual parts of the pipeline.

## Screenshots & Demo

<p align="center">
  <img src="docs/assets/showcase.png" width="100%" alt="DynamicCubesRenderer scenes and rendering modes">
</p>

<p align="center">
  <img src="docs/assets/demo.gif" width="720" alt="Rotating cubes and rendering mode controls">
</p>

The screenshots below were taken in Windows Terminal with a 128 × 36 cell viewport.

| Classic Cubes | ASCII Shading |
| --- | --- |
| ![Classic Cubes](docs/assets/screenshots/classic-cubes.png) | ![ASCII Shading](docs/assets/screenshots/ascii-shading.png) |
| **Wireframe** | **ANSI Color** |
| ![Wireframe](docs/assets/screenshots/wireframe.png) | ![ANSI Color](docs/assets/screenshots/ansi-color.png) |
| **Depth Visualization** | **Stress Test** |
| ![Depth Visualization](docs/assets/screenshots/depth-visualization.png) | ![Stress Test](docs/assets/screenshots/stress-test.png) |

## Features

### Rendering

- Triangle rasterization with a Z-buffer and back-face culling.
- Homogeneous clipping against all six frustum planes.
- Perspective and orthographic projection.
- Perspective-correct interpolation of surface attributes.
- Directional Lambertian lighting with an ambient component.
- Five rendering modes, including hidden-line wireframe and 24-bit ANSI color.
- Compensation for the width-to-height ratio of terminal characters.

### Scenes and controls

- Six built-in scenes, from three rotating cubes to a grid of 120 objects.
- Independent object transforms, linear and angular velocities, and colors.
- Camera movement, rotation and projection controls.
- Frame-rate-independent animation with adjustable speed and pause.

### Terminal and offline rendering

- Non-blocking input, window resize handling and a live statistics panel.
- Alternate screen buffer and terminal state restoration on normal exit.
- Deterministic headless rendering to plain text or ANSI output.
- Built-in frame timing measurements and an optional benchmark suite.

## Technology Stack

| Area | Technology | Used for |
| --- | --- | --- |
| Language | C++20, standard library | Application and rendering core |
| Graphics | CPU rasterizer | Geometry, projection, clipping, lighting and depth testing |
| Windows | Win32 console API, VT sequences | Input, output and terminal state |
| POSIX | `termios`, `ioctl`, `O_NONBLOCK` | Terminal input and resize handling |
| Build | CMake 3.25+, Ninja or Visual Studio | Configuration and compilation |
| Testing | CTest | Unit and headless integration tests |
| Code quality | clang-format, clang-tidy, ASan/UBSan | Formatting, static analysis and runtime checks |
| CI | GitHub Actions | Build and test configurations |

## Architecture

The project is split into two main parts: the `dcr_core` library, which handles geometry, scenes and rendering, and the executable, which manages input, animation, timing and terminal output. The renderer does not depend on Win32 or POSIX terminal headers.

```mermaid
flowchart LR
    A[Scene and camera] --> B[Renderer]
    B --> C[Clipping and projection]
    C --> D[Rasterizer]
    D --> E[Framebuffer and Z-buffer]
    E --> F[FrameComposer]
    F --> G[TerminalSession]
```

### Coordinate system

| Property | Convention |
| --- | --- |
| World space | Right-handed: +X right, +Y up, +Z toward the viewer |
| Camera direction | −Z |
| Matrix storage | Row-major |
| Vectors | Column vectors |
| Transform order | `projection * view * model` |
| NDC depth | −1 at the near plane, +1 at the far plane |
| Projection aspect ratio | `width / (height * cellAspect)` |

### Rendering a frame

The application updates the scene using the elapsed time. Each object references a mesh and stores its own transform and material. Multiple objects can share the same immutable mesh.

The renderer calculates the transformation matrices, transforms the vertices and clips the triangles in homogeneous coordinates. After projection and back-face culling, the rasterizer converts the visible geometry into terminal cells. The depth test determines which surface is visible at each cell; lighting determines its character and color. The wireframe mode uses unique mesh edges and a depth prepass to hide occluded lines.

The framebuffer stores character/color data separately from the floating-point depth buffer. Geometry queues and output buffers are reused between frames to avoid unnecessary allocations. `FrameComposer` adds the status and statistics panels and serializes the frame for `TerminalSession`.

The Windows backend uses console input events and a reusable high-resolution waitable timer. The POSIX backend uses `termios` and non-blocking input. Both are separate from the rendering code.

See [docs/architecture.md](docs/architecture.md) for matrix formulas, clipping, interpolation and terminal implementation details.

## Project Structure

```text
DynamicCubesRenderer/
├── .github/workflows/ci.yml
├── benchmarks/
│   ├── benchmark.cpp
│   └── windows-gcc16-release.csv
├── docs/
│   ├── architecture.md
│   └── assets/
│       ├── logo.svg
│       ├── showcase.png
│       ├── social-preview.png
│       ├── demo.gif
│       └── screenshots/
├── include/dcr/
│   ├── app/
│   ├── geometry/
│   ├── math/
│   ├── rendering/
│   ├── scene/
│   ├── terminal/
│   └── version.hpp
├── src/
│   ├── app/
│   ├── geometry/
│   ├── math/
│   ├── rendering/
│   ├── scene/
│   ├── terminal/
│   │   ├── windows/
│   │   └── posix/
│   └── main.cpp
├── tests/
├── CMakeLists.txt
├── CMakePresets.json
├── README.md
└── README.ru.md
```

Headers are in `include/dcr/`, implementations in `src/`. Tests and benchmarks use the same rendering core as the application.

## Getting Started

### Requirements

- CMake 3.25 or newer.
- A C++20 compiler: MSVC 2022, GCC 13+ or Clang 16+ recommended.
- Ninja for the standard CMake presets.
- Git.

Windows Terminal is recommended on Windows. clang-format and clang-tidy are optional development tools.

```bash
git clone https://github.com/xtekuroha/DynamicCubesRenderer.git
cd DynamicCubesRenderer
```

### Linux and macOS

```bash
cmake --preset release
cmake --build --preset release --parallel
./build/release/dynamic-cubes-renderer --scene classic
```

### Windows (MSVC)

```powershell
cmake --preset msvc-release
cmake --build --preset msvc-release --parallel
.\build\msvc-release\Release\dynamic-cubes-renderer.exe --scene classic
```

With Ninja and a C++20 compiler on Windows, the `release` preset can also be used:

```powershell
cmake --preset release
cmake --build --preset release --parallel
.\build\release\dynamic-cubes-renderer.exe --scene classic
```

Linux and macOS builds are configured in CI but have not yet been verified; see [Platform Support](#platform-support).

### Installation

```bash
cmake --install build/release --prefix ./dist
```

## Usage

Run `dynamic-cubes-renderer` from a terminal. On Windows, the executable has the `.exe` extension. For redirected output, use `--headless`.

### Rendering modes

| Mode | Argument | Description |
| --- | --- | --- |
| ASCII Solid | `ascii` | Shaded surfaces using ASCII character density |
| Wireframe | `wireframe` | Visible mesh edges |
| Face Characters | `faces` | Different characters for individual faces |
| ANSI Color | `ansi` | Colored shading; falls back to ASCII when color is disabled |
| Depth Visualization | `depth` | Relative depth of visible surfaces |

### Scenes

| Scene | Argument | Description |
| --- | --- | --- |
| Classic Cubes | `classic` | Three rotating cubes of different sizes |
| Cube Grid | `grid` | A grid of cubes sharing one mesh |
| Depth Test | `depth` | Overlapping objects for testing depth ordering |
| Lighting Showcase | `lighting` | Cubes and an octahedron |
| Clipping Test | `clipping` | An object moving through the near plane |
| Stress Test | `stress` | 120 rotating cubes, 1,440 triangles before culling |

### Controls

| Key | Action |
| --- | --- |
| `Space` | Pause/resume |
| `Q`, `Esc`, `Ctrl+C` | Exit |
| `M` | Change rendering mode |
| `C` | Change scene |
| `R` | Reset camera |
| `H` | Toggle help |
| `F` | Toggle statistics |
| `P` | Switch projection |
| `+` / `-` | Adjust rotation speed |
| `W` / `S` | Move forward/backward |
| `A` / `D` | Move left/right |
| Left / Right | Turn camera left/right |
| Up / Down | Look up/down |

### Examples

```bash
dynamic-cubes-renderer --scene lighting --mode ansi --color
dynamic-cubes-renderer --fps 0 --scene grid
```

Save a frame to a file without opening an interactive session:

```bash
dynamic-cubes-renderer --headless --scene classic --mode ascii \
  --frames 120 --width 140 --height 40 -o frame.txt
```

Headless mode advances the scene in fixed 1/60-second steps and renders the final frame. Repeated runs with the same settings produce deterministic output. Add `--color` for ANSI output.

## Configuration

### Command-line options

| Option | Meaning |
| --- | --- |
| `--help`, `-h` | Show CLI help. |
| `--version`, `-v` | Print the version. |
| `--fps <0..1000>` | Interactive target FPS; `0` means uncapped. Default `60`. |
| `--mode <name>` | `ascii`, `wireframe`, `faces`, `ansi` or `depth`. |
| `--scene <name>` | `classic`, `grid`, `depth`, `lighting`, `clipping` or `stress`. |
| `--color` | Force ANSI color where the active terminal supports VT sequences. |
| `--no-color` | Disable all color output, including the HUD. |
| `--no-hud` | Render only the framebuffer area, without header/status/statistics panels. |
| `--cell-aspect <0.5..4.0>` | Terminal cell height/width ratio used for projection compensation. Default `2.0`. |
| `--headless` | Render without an interactive terminal. |
| `--frames <1..100000>` | Number of fixed simulation steps before the final headless frame; also benchmark sample count. |
| `--width <16..4096>` | Headless screen width in terminal cells. Default `120`. |
| `--height <6..4096>` | Headless screen height in terminal cells. Default `40`. |
| `--output <path>`, `-o` | Write the headless frame to a file instead of stdout. |
| `--benchmark` | Run the benchmark and exit. Implies headless execution. |

Color is disabled automatically when `NO_COLOR` is set, `TERM=dumb`, or stdout is redirected. Headless output defaults to plain text. Use `--color` to request ANSI output.

If the geometry appears stretched, adjust `--cell-aspect` to match your terminal font. The default is 2.0 (cell height divided by width).

The interactive loop uses `std::chrono::steady_clock`, clamps large time steps to 100 ms and calculates FPS over the last 120 frames. The default cap is 60 FPS; `--fps 0` removes it.

### CMake options

| Option | Default | Purpose |
| --- | --- | --- |
| `BUILD_TESTING` | `ON` | Build the three unit-test executables and register CTest cases. |
| `DCR_BUILD_BENCHMARKS` | `OFF` | Build the reproducible `dcr_benchmarks` suite. |
| `DCR_ENABLE_SANITIZERS` | `OFF` | Add ASan/UBSan compiler and linker flags where supported. |
| `DCR_WARNINGS_AS_ERRORS` | `OFF` | Promote compiler warnings to errors; the Debug preset enables it. |

## Testing & Code Quality

```bash
cmake --preset debug
cmake --build --preset debug --parallel
ctest --preset debug
```

The tests cover vector and matrix operations, projection, normal transforms, clipping, triangle rasterization, depth ordering, framebuffer resizing, CLI parsing, frame timing and input state. CTest also checks plain-text and ANSI headless file output.

### Windows test results

| Check | Result |
| --- | --- |
| GCC 16.2 Debug and Release | Passed, no compiler warnings |
| MSVC 19.44 Release and ASan Debug | Passed, no compiler warnings |
| Unit test cases | 46 passed (10 math, 20 rendering, 16 application) |
| CTest | 5/5 passed in each tested configuration |
| MSVC AddressSanitizer | 5/5 passed |
| clang-format 19.1.5 | 49 C++ files checked |
| clang-tidy 19.1.5 | 23 Windows-compatible translation units, no warnings |
| Headless output | Repeated plain-text and ANSI runs were byte-identical |

### Sanitizers

GCC/Clang:

```bash
cmake --preset asan
cmake --build --preset asan --parallel
ctest --preset asan
```

MSVC:

```powershell
cmake --preset msvc-asan
cmake --build --preset msvc-asan --parallel
ctest --preset msvc-asan
```

ASan was tested on Windows. UBSan has not been run locally because the installed toolchains do not provide the required runtime.

### Formatting and static analysis

```bash
git ls-files '*.cpp' '*.hpp' | xargs clang-format --dry-run --Werror
```

On POSIX, configure the compile database and run clang-tidy:

```bash
cmake --preset debug -DDCR_BUILD_BENCHMARKS=ON
find src tests benchmarks -name '*.cpp' ! -name 'terminal_windows.cpp' -print0 \
  | xargs -0 clang-tidy -p build/debug --header-filter='include/dcr/.*' --warnings-as-errors='*'
```

The project settings are in `.clang-format` and `.clang-tidy`. GitHub Actions is configured for Windows, Linux and macOS; remote CI results are not available yet.

## Performance

Benchmarks were run on an AMD Ryzen 7 9700X with 31.1 GiB RAM, Windows 11 Pro (10.0.26300), MinGW-w64 GCC 16.2.0, CMake 4.4.4 and Ninja, using a Release build.

The following measurements use a 160 × 44 cell framebuffer without terminal presentation:

| Scene / mode | Mean (ms) | P95 (ms) | P99 (ms) | Headless FPS |
| --- | ---: | ---: | ---: | ---: |
| Classic / ASCII | 0.063 | 0.091 | 0.153 | 15,782 |
| Classic / Wireframe | 0.034 | 0.042 | 0.054 | 29,467 |
| Classic / ANSI | 0.069 | 0.082 | 0.088 | 14,552 |
| Stress / ASCII | 0.387 | 0.787 | 0.967 | 2,585 |

Each case uses 10 warm-up frames and 180 measured frames. The separate stress breakdown uses 20 warm-up frames and 300 measured frames: geometry and clipping 0.126 ms, rasterization 0.246 ms, serialization 0.028 ms.

In Windows Terminal, the application ran at 58.9–59.0 FPS with the 60 FPS cap enabled (HUD average over 120 frames). Actual display speed depends on the terminal, font, viewport and color mode.

### Running the benchmarks

```bash
cmake --preset release -DDCR_BUILD_BENCHMARKS=ON
cmake --build --preset release --parallel
./build/release/dcr_benchmarks
```

Or measure a single scene:

```bash
dynamic-cubes-renderer --benchmark --scene stress --mode ascii \
  --frames 300 --width 160 --height 44
```

Raw results: [windows-gcc16-release.csv](benchmarks/windows-gcc16-release.csv).

## Platform Support

| Platform | Status |
| --- | --- |
| Windows 11 / Windows Terminal | Interactive mode tested, including input, resize, colors and shutdown |
| Windows / MinGW-w64 GCC | Debug and Release tested |
| Windows / MSVC | Release and ASan Debug tested |
| Linux / GCC and Clang | POSIX backend and CI configuration present; not yet tested |
| macOS / Apple Clang | POSIX backend and CI configuration present; not yet tested |

## Known Limitations

- No anti-aliasing, SIMD or multithreaded rasterization.
- Wide Unicode character widths are not handled separately.
- POSIX input uses key repeat and a release timeout because terminals generally do not report key-up events.
- Depth Visualization represents relative visible depth, not physical distance.
- Terminal restoration cannot be guaranteed after forced process termination.
- Large framebuffers and long interactive sessions have not been exhaustively tested.

## Roadmap

- Verify Linux/macOS terminal behavior and run the sanitizer CI jobs.
- Improve Unicode character width handling and make the glyph set configurable.
- Add reference-frame tests and longer resize/input tests.
- Profile larger scenes before considering SIMD or parallel rasterization.

## Contributing

Keep platform-specific code in the terminal backend. Add a regression test when changing clipping, rasterization, input handling or other core behavior. Run the tests and formatting checks before submitting a pull request. Update the documentation when changing command-line options or rendering behavior.

## License

See [LICENSE](LICENSE) for the source code license. Third-party tools and platforms are subject to their own licenses.
