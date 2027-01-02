# HummingbirdSRC

A small, dependency-light C++17 game engine for the web. It renders real 3D
scenes with raw **WebGL2** (GLSL ES 3.00 shaders) and is compiled to
WebAssembly with **Emscripten** — no JavaScript game framework, no Three.js.
The same sources are vendored as `engine/` inside the reference game
[Addie's Slaughterhouse](https://github.com/hummingbird-9/Addies-Slaughterhouse).

## Features

- **Renderer** (`src/renderer/WebGL3DRenderer.*`)
  - PBR Cook-Torrance shader: GGX normal distribution, Fresnel-Schlick,
    Smith geometry term, albedo/normal/roughness/emissive maps, vertex colours.
  - 2048x2048 PCF soft shadow map, up to 8 dynamic spot/point lights plus a
    hemisphere ambient term.
  - SSAO pass + bilateral blur, height-based volumetric fog composite,
    HDR RGBA16F targets (RGBA8 fallback), bloom, ACES filmic tone mapping and
    vignette post pass.
  - Quality auto-detection: software rasterizers (SwiftShader, llvmpipe, ...)
    switch to a reduced preset; `?quality=low|high` overrides it.
- **Meshes and textures**: `MeshBuilder` (boxes, cylinders, spheres, UV quads),
  indexed VAO meshes, procedural textures generated at startup (concrete,
  tiles, brick, wood, steel, meat, ceiling, emissive signs, blood decals,
  night windows), a 5x7 pixel font and a built-in PNG decoder (`PngDecoder`,
  8-bit gray/RGB/palette/gray+alpha/RGBA, backed by Emscripten's zlib port).
- **SpriteTo3DMesh** (`src/loaders/SpriteTo3DMesh.*`): scans a 2D sprite for
  pixels with alpha > threshold and extrudes every pixel into a voxel block
  (front/back UVs, relief walls, vertex normals, PBR material) — 2D pixel art
  becomes a real 3D character that casts and receives shadows.
- **ECS** (`src/core/ECS.hpp`): registry with typed component pools
  (Transform, Velocity, Render, Interactable, AudioEmitter) and queries.
- **Input** (`src/core/InputManager.*`): keyboard and mouse state, click to
  request pointer lock, relative mouse look, sensitivity, key press/release
  edge detection and a key interceptor for UI layers.
- **Physics** (`src/physics/`): capsule vs AABB collision and resolution,
  ground probe, slide movement, ray vs AABB and ray vs sphere picking.
- **UI** (`src/ui/`): DOM HUD (title, hint, prompt, crosshair, lock hint) and
  a dialogue system with nodes, choices, arrow-key highlight and Enter to
  confirm. All overlays use `pointer-events: none`.
- **Audio** (`src/audio/SpatialAudio.*`): Web Audio HRTF panner spatial sound
  and 2D playback with synthesized voices (tones, blips, noise bursts, hum,
  room tone, creaks) and file playback.
- **Engine shell** (`src/HummingbirdEngine.*`): canvas sizing with DPR caps,
  resize handling, main loop, module wiring.

## Layout

```
src/hummingbird.hpp        single include for games
src/HummingbirdEngine.*    bootstrap, resize, main loop
src/core/                  math + camera, ECS, input
src/renderer/              WebGL2 renderer, meshes, procedural textures, font
src/shaders/               GLSL ES 3.00 shaders
src/loaders/               PngDecoder, SpriteTo3DMesh
src/physics/               collision, ray casting
src/ui/                    DOM helpers, HUD, dialogue
src/audio/                 spatial audio
scripts/embed_shaders.py   regenerates src/shaders/EmbeddedShaders.hpp
```

## Embedding the shaders

The `.vert` / `.frag` files in `src/shaders/` are embedded into a generated
header before compiling:

```
python3 scripts/embed_shaders.py
```

Run it from the repository root after editing any shader.

## Building a game

```
em++ -std=c++17 -O2 -I src \
  game/main.cpp $(find src -name '*.cpp' | sort) \
  -o index.html --shell-file game/shell.html \
  -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 \
  -sALLOW_MEMORY_GROWTH=1 -sFORCE_FILESYSTEM=1 -sUSE_ZLIB=1 \
  -sENVIRONMENT=web -sEXPORTED_FUNCTIONS='["_main"]' \
  --preload-file assets
```

A game implements `Setup()`, `Update(float dt)` and `Render()`, then calls
`HummingbirdEngine::Run(Update, Render)`. See
[Addie's Slaughterhouse](https://github.com/hummingbird-9/Addies-Slaughterhouse)
for a complete first-person game built on this engine (level, player
controller, dialogue graph, sprite-extruded character and spatial audio).
