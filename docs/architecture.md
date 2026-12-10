# Architecture

DynamicCubesRenderer is intentionally a compact CPU renderer, not a game engine. The core has no dependency on a terminal API, a graphics API, or a windowing system. The terminal is an output and input adapter around the same rendering code exercised by tests and benchmarks.

## Component map

```mermaid
flowchart LR
    Input[Terminal input] --> App[Application]
    Clock[FrameClock / frame wait] --> App
    App --> Scene[Scene + Camera]
    Scene --> Renderer[Renderer]
    Renderer --> Geometry[Model / View / Clip]
    Geometry --> Raster[Rasterizer]
    Raster --> FB[Framebuffer + Z-buffer]
    FB --> Composer[FrameComposer]
    App --> Composer
    Composer --> Presenter[ANSI serializer + TerminalSession]
```

| Component | Responsibility |
|---|---|
| `Camera` | View matrix, perspective or orthographic projection, local movement |
| `Mesh` | Immutable indexed triangle geometry, face glyphs, edge adjacency |
| `Transform` | Translation, Euler rotation, scale, model and normal matrices |
| `Scene` | Shared meshes, renderables, animation state, lighting, camera |
| `Renderer` | Per-frame geometry build, clipping, culling, queues and raster dispatch |
| `Rasterizer` | Triangle coverage, depth test, perspective-correct attributes, line raster |
| `Framebuffer` | Character/color cells and floating-point depth buffer |
| `FrameComposer` | HUD layout and composition into an in-memory screen |
| `TerminalSession` | Platform terminal setup, non-blocking input, presentation, restoration |
| `FrameClock` / `waitUntilFrame` | Frame timing, spike clamp, FPS measurement and platform pacing |
| `Application` | Mode/scene state, controls, resize handling and main loop |

## Coordinate and matrix contract

The renderer uses one convention throughout:

- World space is right-handed.
- `+X` points right, `+Y` points up, and `+Z` points toward the viewer.
- The camera looks down `-Z` in view space.
- The perspective near plane maps to NDC `z = -1`; the far plane maps to `z = +1`.
- Matrices are row-major and operate on column vectors: `v' = M * v`.
- Transform composition is left-to-right: `projection * view * model`.
- Internal angles are radians. `radians()` is the only conversion point from degrees.
- Model transforms are `translation * rotationZ * rotationY * rotationX * scale`.
- Geometric coordinate conversion to cells occurs only after clipping and perspective divide.

The normal matrix is `transpose(inverse(upper_left_3x3(model)))`. `Transform` builds the equivalent `rotation * diag(1/sx, 1/sy, 1/sz)` once per object, so non-uniform scale is handled correctly and no trigonometric functions are recomputed per vertex.

## Math layer

`include/dcr/math/vec.hpp` contains `Vec2`, `Vec3`, `Vec4`, dot products, cross product, length and normalization. Normalization returns an optional result for zero vectors; callers choose an explicit fallback where a direction is required.

`include/dcr/math/mat.hpp` contains only the matrix operations used by this renderer:

- `Mat3` for normals and rotation,
- `Mat4` for affine and projection transforms,
- translation, scaling, per-axis rotation and Euler composition,
- `lookAt`,
- perspective and orthographic projections,
- 3x3 inverse and normal-matrix helpers.

The math headers do not know about terminals, framebuffers, or scenes.

## Camera and viewport

`Camera` stores position, yaw, pitch, vertical FOV, near/far planes, and the current projection mode. Its forward vector is

```text
(cos(pitch) * sin(yaw), sin(pitch), -cos(pitch) * cos(yaw))
```

Pitch is clamped to approximately `±89°` to keep the view basis well-defined.

The framebuffer aspect passed to the projection is

```text
aspect = framebufferWidth / (framebufferHeight * cellAspect)
```

The default `cellAspect` is `2.0`, compensating for terminal cells being approximately twice as tall as they are wide. This makes a physical square look square rather than stretched.

After clipping and perspective divide, the viewport conversion is

```text
screenX = (ndcX * 0.5 + 0.5) * framebufferWidth
screenY = (0.5 - ndcY * 0.5) * framebufferHeight
```

with row zero at the top of the terminal.

## Geometry ownership

A `Mesh` owns vertex positions, vertex normals, indexed triangles, face glyph indices and unique edges. Each edge records the two faces that share it, which is used for hidden-line filtering. Meshes are immutable after construction and are shared through `std::shared_ptr<const Mesh>`.

A `Renderable` owns only its own mutable state:

- shared mesh pointer,
- position, Euler rotation and non-uniform scale,
- angular and linear velocity,
- optional bouncing motion bounds,
- tint color,
- visibility.

This separates reusable geometry from per-object animation and prevents the cube surface generation from being tied to screen coordinates.

## Pipeline

```mermaid
flowchart TD
    A[Scene update] --> B[Model transform]
    B --> C[View transform]
    C --> D[Projection to clip space]
    D --> E[Frustum clipping]
    E --> F[Perspective divide]
    F --> G[Viewport mapping]
    G --> H[Back-face culling]
    H --> I[Rasterization]
    I --> J[Depth test]
    J --> K[Lighting / glyph selection]
    K --> L[Frame composition]
    L --> M[Terminal presentation]
```

The implementation order is slightly optimized: back-face culling happens in world space before homogeneous clipping because it avoids clipping work for surfaces that cannot be visible. The final surface result is equivalent for closed opaque meshes.

### Geometry phase

For every visible object:

1. `Transform::matrices()` computes the model and normal matrices once.
2. All mesh vertices and normals are transformed once into reusable renderer buffers.
3. Each triangle is tested for degenerate area and back-face orientation.
4. Its three clip-space vertices are clipped against the six frustum planes.
5. The resulting convex polygon is triangulated as a fan into screen-space raster triangles.
6. Front-facing edge adjacency is recorded; only edges touching a front-facing face are queued.

The frustum planes are:

```text
left:   x + w >= 0
right: -x + w >= 0
bottom: y + w >= 0
top:    -y + w >= 0
near:   z + w >= 0
far:   -z + w >= 0
```

Sutherland-Hodgman clipping is performed in homogeneous clip space, so geometry crossing or lying behind the camera is handled before division by `w`. Degenerate or zero-area triangles are discarded.

### Rasterization phase

Triangles are rasterized with edge functions and screen-space barycentric coordinates. The bounding box is clamped to the framebuffer, so off-screen geometry cannot produce negative or out-of-range indices.

Perspective-correct attributes use

```text
weight_i = screenWeight_i * (1 / w_i) / sum(screenWeight_j * (1 / w_j))
```

The interpolated surface normal is normalized before Lambert shading. NDC depth is interpolated in screen space and tested with a strict `less-than` comparison in a Z-buffer that is initialized to positive infinity. A fragment is shaded only after it passes the depth test, which avoids unnecessary lighting work.

There is no anti-aliasing or multisampling. The rasterizer does not use implicit float-to-integer geometry conversions; integer coordinates are produced only by the raster stage after clipping and viewport mapping.

### Wireframe

Wireframe mode uses the mesh's unique edge list rather than triangle diagonals. Each edge is clipped as a 3D line in homogeneous space and rasterized with a DDA loop. A depth-only front-face prepass is rendered first, then edges are accepted only when their depth is within a small bias of the visible surface depth. Edges whose adjacent faces are both back-facing are not queued. This removes the hidden back-side edges while keeping shared edges of visible faces.

### Shading

The lighting model is deliberately small:

```text
diffuse = max(dot(worldNormal, directionToLight), 0) * lightIntensity
illumination = clamp(ambientLuminance + lightLuminance * diffuse, 0, 1)
litColor = (ambientColor + lightColor * diffuse) * materialColor
```

The object normal is transformed with the normal matrix, so it stays perpendicular to the surface under non-uniform scale. The ASCII glyph is chosen from a fixed visual-density ramp (`.:-=+*#%@`). ANSI color mode uses the same density ramp with 24-bit foreground colors; the HUD uses color independently of the selected scene mode.

Depth visualization remaps the current frame's visible NDC depth range to a glyph/color gradient. It is a relative per-frame visualization intended to make Z-buffer ordering visible, not a physical distance readout.

## Framebuffer and composition

`Framebuffer` owns contiguous `std::vector<Cell>` and `std::vector<float>` storage. `Cell` contains a Unicode code point and a foreground color. The renderer clears both buffers with `std::fill`; resizing uses checked dimensions and rejects allocations above a fixed safety limit.

`FrameComposer` owns:

- the character screen buffer and HUD layout policy,
- a reusable serialization string,
- reusable header, status and statistics strings,
- a separate scene framebuffer supplied by the renderer.

The application fills the scene framebuffer first, then the composer adds the header, status line, optional statistics panel and optional help overlay. The complete frame is serialized into one string and passed to `TerminalSession::present`, which performs one buffered write followed by a flush. ANSI color changes are emitted only when the foreground color or bold state changes; each row is positioned explicitly and erased to the end of the line. The terminal's alternate screen and disabled autowrap prevent scrolling and accidental wrapping.

## Terminal and input boundary

The public terminal header contains no platform conditionals. CMake selects exactly one implementation:

- `src/terminal/windows/terminal_windows.cpp`
- `src/terminal/posix/terminal_posix.cpp`

Windows uses console modes, VT processing, UTF-8 code pages, a hidden cursor, a non-blocking `ReadConsoleInputW` queue and a console control handler. POSIX uses `termios`, `ioctl(TIOCGWINSZ)`, `O_NONBLOCK`, and signal handlers that only set a `sig_atomic_t` flag.

`TerminalSession` is RAII. Its destructor restores:

- the previous terminal attributes and file flags,
- the previous Windows console modes and code pages,
- cursor visibility,
- the alternate screen,
- autowrap,
- signal handlers where applicable.

A forced process kill or power loss cannot be handled by any user-space renderer; normal exits, exceptions and handled Ctrl+C/SIGTERM paths restore the terminal.

## Frame loop

```mermaid
sequenceDiagram
    participant App
    participant Input
    participant Scene
    participant Renderer
    participant Composer
    participant Terminal
    participant Timing

    App->>App: steady_clock frame start
    App->>Input: poll and edge-process keys
    App->>Scene: update(dt, angular scale)
    App->>Renderer: render(scene, mode)
    Renderer-->>App: framebuffer + stats
    App->>Composer: compose HUD and serialize
    Composer-->>App: one frame string
    App->>Terminal: write frame
    App->>Timing: waitUntilFrame(deadline)
```

`FrameClock` reads `std::chrono::steady_clock`, clamps anomalous delta-time values to 100 ms and records the last 120 frame durations for FPS/frame-time display. Simulation angles use elapsed seconds, not per-frame increments. `waitUntilFrame` uses a reusable high-resolution waitable timer on Windows and `std::this_thread::sleep_until` on POSIX. An uncapped run is available with `--fps 0`; while paused, the loop deliberately slows to a low redraw cadence rather than busy-waiting.

## Rendering modes

| Mode | Surface | Visibility |
|---|---|---|
| ASCII Solid | Density glyph from Lambert illumination | Z-buffer, back-face culling |
| Wireframe | Unique mesh edges, hidden-line filtering | Depth prepass |
| Face Characters | Original per-face glyph identity | Z-buffer, back-face culling |
| ANSI Color | Shaded colored density glyphs | Z-buffer, back-face culling |
| Depth Visualization | Relative normalized NDC-depth glyph/color ramp | Z-buffer, back-face culling |

## Testing strategy

The test binaries are split by subject:

- `dcr_tests_math`: vector algebra, zero vectors, matrix composition, rotations, inverses, normal matrices, projection and view transforms.
- `dcr_tests_rendering`: framebuffer bounds, clipping, rasterization, perspective divide, depth testing, hidden-line behavior, degenerate triangles, mesh sharing, malformed indices and deterministic frame comparisons.
- `dcr_tests_app`: CLI validation, layout/minimum sizes, clock clamping, FPS independence of simulation, input edge handling, HUD composition and resize behavior.

The tests use a small local assertion harness so the production build has no test-framework dependency. The CI workflow also provides AddressSanitizer, UndefinedBehaviorSanitizer where supported, formatting checks and clang-tidy static analysis.
