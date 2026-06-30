# ImGui Docking Editor Shell

BareEngine Editor is an ImGui host process with a DX12 scene viewport embedded in a docked layout.

## What problem does this solve?

Authors need a familiar editor workspace — hierarchy, scene view, inspector — without building a custom UI toolkit. Dear ImGui with the docking branch provides fast iteration, movable panels, and a menu bar while the engine renders 3D content through `BareRender`.

## How BareEngine solves it

| File | Role |
|------|------|
| `editor/shell/main.cpp` | Entry point: init → frame loop |
| `editor/shell/EditorApp.hpp` | Editor lifecycle API |
| `editor/shell/EditorApp.cpp` | ImGui docking UI, viewport rect, DX12 present |
| `engine/render/src/dx12_device.cpp` | Swap-chain cube draw + SRV heap for ImGui |
| `third_party/imgui/` | Vendored Dear ImGui (docking branch) + Win32/DX12 backends |

### Frame order

1. Poll Win32 events (forwarded to `ImGui_ImplWin32_WndProcHandler`).
2. `ImGui_ImplDX12_NewFrame` / `ImGui_ImplWin32_NewFrame` / `ImGui::NewFrame`.
3. Build docking layout: menu bar **BareEngine Editor**, panels **Hierarchy**, **Scene Viewport**, **Inspector**.
4. Record scene viewport screen rect from the Scene Viewport panel.
5. `ImGui::Render`.
6. `IRenderDevice::begin_frame` → draw default cube mesh in viewport scissor → `ImGui_ImplDX12_RenderDrawData` on the same command list → `end_frame` / present.

Default docking is built once with `ImGui::DockBuilder*` (left Hierarchy, center Scene Viewport, right Inspector).

## Key code paths

- `io.ConfigFlags |= ImGuiConfigFlags_DockingEnable` in `EditorApp::init`.
- `bare::render::SceneViewport` sets D3D12 viewport/scissor for the cube draw.
- `bare::core::Window::set_message_callback` routes input to ImGui without pulling ImGui into `BareCore`.
- Resize: `ImGui_ImplDX12_InvalidateDeviceObjects` → `IRenderDevice::resize` → `CreateDeviceObjects`.

## Alternatives considered

- **Qt / WPF shell** — heavier tooling cost; deferred for solo-dev velocity.
- **Offscreen viewport texture** — more flexible for picking; M0 renders directly into the swap-chain region under a transparent viewport panel.
- **Multi-viewport ImGui windows** — disabled in M0 to keep a single DXGI swap chain.

## Manual acceptance (M0)

| Check | Expected |
|-------|----------|
| Launch `BareEditor.exe` | Window opens, no crash |
| Docking layout | Hierarchy (left), Scene Viewport (center), Inspector (right) |
| Viewport | Grid overlay + colored DX12 cube |
| Resize | Drag window edges; rendering continues without crash |
| Frame rate | ~60 FPS with vsync (`Present(1, 0)`) |

## Further reading

- [Dear ImGui docking](https://github.com/ocornut/imgui/wiki/Docking)
- `docs/specs/2026-06-30-bareengine-editor-design.md` section 5.6
- `learn/rendering/dx12-forward-pipeline.md`