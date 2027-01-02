ADDIE'S SLAUGHTERHOUSE - ASSET FOLDER
=====================================

addie.png
  100x100 pixel-art sprite of Addie. At startup it is converted into a real
  3D mesh: every pixel with alpha > 128 becomes an extruded voxel block with
  front/back UVs, vertex normals and a PBR material (see
  engine/src/loaders/SpriteTo3DMesh.cpp). The mesh is embedded in the
  slaughterhouse level, casts and receives shadows, and turns to face the
  player.

classmate1.png, phone_kid.png
  Extra character sprites kept from earlier versions of the game. They are
  not loaded by the current 3D level but can be extruded the same way with
  SpriteTo3DMesh::Load().

All files are packed into index.data by `--preload-file assets`.
Rebuild the game with `scripts/build_web.sh`.
