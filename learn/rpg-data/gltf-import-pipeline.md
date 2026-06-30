# glTF Import Pipeline (M1)

## Problem

Editor must import external meshes into project assets and bind them to scene entities for rendering and save/reload.

## Approach

`bare::asset::GltfImporter` parses glTF 2.0 JSON (external `.bin` buffers). Imported meshes upload via `IRenderDevice::register_mesh()`. Scene serializer stores `asset_path`; GPU `mesh_handle` is rehydrated on load.

## Key files

- `engine/asset/src/gltf_importer.cpp`
- `editor/shell/EditorApp.cpp` (`import_gltf_asset`, `ensure_entity_mesh_loaded`)