# Addie's Slaughterhouse

A first-person 3D WebGL2 game written in C++17 on the **HummingbirdSRC** engine
(a vendored copy lives in `engine/`). No JavaScript game framework and no
Three.js: the whole renderer, ECS, input, collision, dialogue and audio code is
C++ compiled to WebAssembly with Emscripten.

## Play

Open `index.html` from any static web server (the repo root is the built game):

```
python3 -m http.server 8000
# then open http://localhost:8000/
```

Controls:

| Input | Action |
| --- | --- |
| Click the scene | Lock the mouse (first-person look) |
| Mouse | Look around while locked |
| `W` `A` `S` `D` | Walk (capsule collision against floor, walls, tables, Addie) |
| `Shift` | Run |
| `Space` | Jump |
| Look at Addie + `E` | Talk |
| `↑` / `↓` | Move the dialogue highlight |
| `Enter` | Confirm choice / continue / close dialogue (re-locks the mouse) |
| `Esc` | Release the mouse |

Add `?quality=low` or `?quality=high` to the URL to force a quality level.
Software renderers (SwiftShader, llvmpipe, ...) switch to the low preset
automatically: 0.6x drawing buffer, smaller SSAO, fewer fog steps, single bloom
pass.

## What is in the scene

- Slaughterhouse room (16 m x 18 m): tiled side walls, brick back wall,
  cracked concrete floor, beamed ceiling, steel work tables with meat slabs,
  butcher block, crates, barrels, hanging rail with hooks, chains and
  carcasses, blood decals, windows, wall fan, neon signs and pendant lamps.
- **Addie** as a 3D mesh extruded from `assets/addie.png`: each opaque sprite
  pixel becomes a voxel block, giving a real 3D relief with front/back UVs,
  vertex normals, PBR material and soft shadows. She stands on the room floor,
  is lit by a shadow-casting spot light and turns to face the player.
- Animated flickering lights, orbiting hook rail, occasional spatial chain
  creaks, ambient room tone.
- Dialogue with Addie: six nodes, arrow-key highlight on square-cornered
  buttons, `Enter` to confirm.

## Engine features (HummingbirdSRC)

- WebGL2 renderer (`engine/src/renderer/WebGL3DRenderer.*`): PBR
  Cook-Torrance shader with GGX distribution, Fresnel-Schlick, normal and
  roughness maps; 2048x2048 PCF shadow map; spot/point/hemisphere lights;
  SSAO pass + blur; volumetric fog composite; HDR RGBA16F targets (with an
  RGBA8 fallback); bloom; ACES filmic tone mapping and vignette post pass.
- Procedural texture library (concrete, tiles, brick, wood, steel, meat,
  ceiling, signs, blood decals, windows) generated at startup in C++.
- Built-in PNG decoder (`PngDecoder`, 8-bit RGBA/RGB/palette/gray, backed by
  Emscripten's zlib) and `SpriteTo3DMesh`, which turns any RGBA sprite into a
  3D voxel mesh.
- ECS registry (`engine/src/core/ECS.hpp`), math/camera (`Math.hpp`),
  input manager with pointer lock (`InputManager.*`).
- Capsule vs AABB collision and movement (`physics/Collision.*`), ray vs AABB
  and ray vs sphere picking (`physics/Raycast.*`).
- DOM HUD and dialogue overlays (`ui/Hud.*`, `ui/DialogueSystem.*`) — all
  overlays use `pointer-events: none` so clicks reach the canvas.
- Spatial audio (`audio/SpatialAudio.*`) built on Web Audio PannerNode (HRTF)
  with synthesized tones, noise bursts, hum, room tone and creaks.

## Build

Requirements: [Emscripten](https://emscripten.org) (`em++` on `PATH`, or an
emsdk checkout in `tools/emsdk`).

```
scripts/build_web.sh
```

This embeds the GLSL shaders into `engine/src/shaders/EmbeddedShaders.hpp`,
compiles the game and engine to WebAssembly (linking Emscripten's zlib port
for PNG decoding) and writes `index.html`, `index.js`, `index.wasm` and
`index.data` to the repo root. Those build outputs are committed so the game
can be served as-is.

## Source layout

```
src/main.cpp          game bootstrap, update/render loop, interaction, audio
src/game/Level.*      slaughterhouse geometry, materials, lights, colliders
src/game/Player.*     first-person controller (walk, run, jump, bob, footsteps)
src/game/Story.hpp    Addie's dialogue graph
shell.html            HTML shell (canvas, loading screen, Module hooks)
engine/               vendored HummingbirdSRC C++ engine (see engine/README notes)
scripts/build_web.sh  release build script
assets/               sprites packed into index.data (addie.png -> 3D mesh)
```

The engine source is also kept in the standalone
[HummingbirdSRC](https://github.com/hummingbird-9/HummingbirdSRC) repository.
