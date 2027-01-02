# HummingbirdSRC (vendored copy)

This folder is a vendored copy of the [HummingbirdSRC](https://github.com/hummingbird-9/HummingbirdSRC)
C++17 / WebGL2 engine. The standalone repository has the same sources at
`src/`, plus its own README with the full engine reference and build notes.

Layout inside this folder:

```
src/hummingbird.hpp        single include for games
src/HummingbirdEngine.*    engine bootstrap, resize handling, main loop
src/core/                  math, camera, ECS registry, input + pointer lock
src/renderer/              WebGL2 renderer, meshes, procedural textures, font
src/shaders/               GLSL ES 3.00 shaders (+ generated EmbeddedShaders.hpp)
src/loaders/               SpriteTo3DMesh (stb_image) sprite -> 3D voxel mesh
src/physics/               capsule/AABB collision, ray casting
src/ui/                    DOM HUD + dialogue overlays
src/audio/                 Web Audio spatial audio (HRTF panner)
scripts/embed_shaders.py   regenerates src/shaders/EmbeddedShaders.hpp
```

Regenerate shader headers after editing any `.vert` / `.frag` file:

```
python3 engine/scripts/embed_shaders.py
```
