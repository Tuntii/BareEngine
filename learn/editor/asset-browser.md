# Asset Browser (M4)

The Asset Browser enumerates importable files under the open project's `assets/` root and places supported types into the active scene.

## Core API

| Unit | Role |
|------|------|
| `editor/project/AssetCatalog.hpp` | Enumerate assets, thumbnail metadata, scene placement |
| `editor/project/GltfSceneImport.hpp` | glTF import path used by placement for mesh entities |

### Enumerate

```cpp
std::vector<bare::editor::AssetEntry> entries;
enumerate_project_assets(project, entries);
```

Each `AssetEntry` carries `relative_path`, `absolute_path`, `kind`, and `extension`.

### Thumbnail metadata

```cpp
AssetThumbnailInfo info;
query_asset_thumbnail(project, entry, info, error);
```

For glTF/glb assets this reports vertex/index counts. Image assets are marked supported with a filename label. Headless CI validates metadata; live GPU thumbnail pixels are deferred.

### Place in scene

```cpp
GltfImportResult result;
place_asset_in_scene(project, world, entry, render_device, result, error);
```

glTF/glb assets become entities with `Transform` + `MeshRenderer` referencing `assets/<file>`.

## Editor UI

- Panel: **Asset Browser** (docked bottom by default)
- **Refresh** re-scans `assets/`
- **Place Selected** imports the highlighted asset into the edit-world
- Drag payload `ASSET_INDEX` onto the panel to place

## Verification

- `BareEditor.exe --test-m4` → `[PASS] criterion1_asset_browser_place`
- `M4IntegrationTests` (CTest)