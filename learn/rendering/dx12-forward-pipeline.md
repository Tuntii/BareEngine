# DX12 Forward Pipeline

BareEngine's first renderer is a minimal DirectX 12 forward pipeline behind `IRenderDevice`.

## What problem does this solve?

The editor viewport and runtime need a backend-agnostic draw API. M0 implements DXGI swap-chain presentation to a Win32 `HWND` with a hardcoded colored cube to validate device lifetime and frame submission.

## How BareEngine solves it

| File | Role |
|------|------|
| `engine/render/include/bare/render/device.hpp` | `IRenderDevice` interface and `create_device` factory |
| `engine/render/src/dx12_device.cpp` | DX12 device, swap chain, PSO, cube geometry |
| `engine/render/tests/render_test.cpp` | Smoke test: init → begin → draw → end |

Pipeline stages per frame:

1. **begin_frame** — wait on fence, reset allocator/command list, transition back buffer to `RENDER_TARGET`, clear dark gray + depth.
2. **draw_mesh** — update world-view-projection constant buffer, indexed draw of cube VB/IB.
3. **end_frame** — transition to `PRESENT`, execute, `Present`, signal fence.

Adapter selection tries hardware DXGI adapters first, then falls back to WARP for headless/CI.

## Key code paths

- Shaders compiled at runtime via `D3DCompile` (position + per-vertex color).
- Root signature: single CBV at `b0` for `row_major float4x4 worldViewProj`.
- `draw_mesh(0, …)` draws the built-in cube; other handles are ignored in M0.

## Alternatives considered

- **Vulkan backend** — stubbed via `Backend::Vulkan`; deferred until after M0.
- **Deferred / PBR** — out of scope for v0.x; forward + ambient only per spec.

## Validation

`BareRenderTests` case `DX12 device init and draw frame` creates a `bare::core::Window`, initializes the device, and submits one frame without crash.

## Further reading

- [DirectX 12 programming guide](https://learn.microsoft.com/en-us/windows/win32/direct3d12/directx-12-programming-guide)
- Spec section 5.2 in `docs/specs/2026-06-30-bareengine-editor-design.md`