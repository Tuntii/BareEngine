# M0 Foundation Sprint — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build the BareEngine skeleton — CMake/.NET build, empty ImGui editor shell, DX12 viewport with a cube, archetype ECS with 10K entity tick, JSON scene round-trip, CoreCLR script lifecycle, and Play/Stop snapshot restore.

**Architecture:** Editor executable hosts ImGui + viewport; links static runtime libs (`BareCore`, `BareRender`, `BareECS`, `BareScripting`). Scene data is JSON on disk. Play mode snapshots scene before sim and restores on Stop.

**Tech Stack:** C++20, CMake 3.25+, MSVC 2022, DirectX 12, Dear ImGui (docking), nlohmann/json, .NET 8 CoreCLR, doctest, xUnit

**Spec:** `docs/specs/2026-06-30-bareengine-editor-design.md`

---

## File Map (M0 creates)

| File | Responsibility |
|------|----------------|
| `CMakeLists.txt` | Root build, subdir includes |
| `engine/core/CMakeLists.txt` | BareCore static lib |
| `engine/core/include/bare/core/types.hpp` | Vec3, Mat4, AABB |
| `engine/core/include/bare/core/log.hpp` | Logging macros |
| `engine/core/include/bare/core/window.hpp` | Win32 window |
| `engine/core/src/window.cpp` | Window impl |
| `engine/core/simd/math_avx2.cpp` | SIMD mat4 multiply |
| `engine/core/tests/math_test.cpp` | doctest math tests |
| `engine/ecs/...` | ECS world |
| `engine/render/...` | IRenderDevice + DX12 |
| `engine/scripting/abi/bare_abi.h` | C ABI |
| `engine/scripting/CoreCLRHost.cpp` | .NET host |
| `editor/shell/main.cpp` | Editor entry |
| `editor/play_mode/Snapshot.cpp` | Scene snapshot |
| `scripting/BareEngine.API/Behaviour.cs` | C# base class |
| `samples/hello_script/HelloScript.cs` | Test script |
| `learn/editor/imgui-docking.md` | Learning doc (end of M0) |

---

### Task 1: Root CMake and BareCore Types

**Files:**
- Create: `CMakeLists.txt`
- Create: `engine/CMakeLists.txt`
- Create: `engine/core/CMakeLists.txt`
- Create: `engine/core/include/bare/core/types.hpp`
- Create: `engine/core/include/bare/core/log.hpp`
- Create: `engine/core/src/log.cpp`
- Create: `engine/core/tests/math_test.cpp`
- Create: `third_party/README.md`

- [ ] **Step 1: Write the failing math test**

```cpp
// engine/core/tests/math_test.cpp
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"
#include "bare/core/types.hpp"

TEST_CASE("Vec3 default is zero") {
    bare::core::Vec3 v{};
    CHECK(v.x == 0.0f);
    CHECK(v.y == 0.0f);
    CHECK(v.z == 0.0f);
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake -B build -G "Visual Studio 17 2022" -A x64 && cmake --build build --target BareCoreTests`

Expected: FAIL — `bare/core/types.hpp` not found

- [ ] **Step 3: Write minimal implementation**

```cpp
// engine/core/include/bare/core/types.hpp
#pragma once
#include <cstdint>

namespace bare::core {

struct Vec3 { float x = 0, y = 0, z = 0; };

struct alignas(16) Mat4 { float m[16]{}; };

struct AABB { Vec3 min{}, max{}; };

} // namespace bare::core
```

```cmake
# CMakeLists.txt (root)
cmake_minimum_required(VERSION 3.25)
project(BareEngine VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_subdirectory(engine)
add_subdirectory(editor)
```

```cmake
# engine/core/CMakeLists.txt
add_library(BareCore STATIC
    src/log.cpp
)
target_include_directories(BareCore PUBLIC include)
add_executable(BareCoreTests tests/math_test.cpp)
target_link_libraries(BareCoreTests PRIVATE BareCore)
target_include_directories(BareCoreTests PRIVATE third_party)
```

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build --target BareCoreTests && ./build/engine/core/Debug/BareCoreTests.exe`

Expected: PASS — 1 test

- [ ] **Step 5: Commit**

```bash
git add CMakeLists.txt engine/ third_party/README.md
git commit -m "feat(core): add BareCore types and doctest scaffold"
```

---

### Task 2: SIMD Mat4 Multiply

**Files:**
- Create: `engine/core/include/bare/core/simd_math.hpp`
- Create: `engine/core/simd/math_avx2.cpp`
- Modify: `engine/core/CMakeLists.txt`
- Modify: `engine/core/tests/math_test.cpp`

- [ ] **Step 1: Write the failing SIMD test**

```cpp
TEST_CASE("simd mat4 multiply identity") {
    bare::core::Mat4 a{};
    bare::core::Mat4 b{};
    for (int i = 0; i < 4; ++i) a.m[i * 4 + i] = 1.0f;
    for (int i = 0; i < 4; ++i) b.m[i * 4 + i] = 1.0f;
    auto r = bare::core::simd::multiply(a, b);
    CHECK(r.m[0] == doctest::Approx(1.0f));
    CHECK(r.m[5] == doctest::Approx(1.0f));
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build --target BareCoreTests && ./build/engine/core/Debug/BareCoreTests.exe`

Expected: FAIL — `simd::multiply` not defined

- [ ] **Step 3: Write minimal AVX2 implementation**

```cpp
// engine/core/include/bare/core/simd_math.hpp
#pragma once
#include "bare/core/types.hpp"

namespace bare::core::simd {
Mat4 multiply(const Mat4& a, const Mat4& b);
}
```

```cpp
// engine/core/simd/math_avx2.cpp
#include "bare/core/simd_math.hpp"
#include <immintrin.h>

namespace bare::core::simd {

Mat4 multiply(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for (int col = 0; col < 4; ++col) {
        __m128 col_vec = _mm_set_ps(b.m[12 + col], b.m[8 + col], b.m[4 + col], b.m[col]);
        for (int row = 0; row < 4; ++row) {
            __m128 row_vec = _mm_loadu_ps(&a.m[row * 4]);
            __m128 mul = _mm_mul_ps(row_vec, col_vec);
            float sum = _mm_cvtss_f32(_mm_hadd_ps(_mm_hadd_ps(mul, mul), mul));
            r.m[row * 4 + col] = sum;
        }
    }
    return r;
}

} // namespace bare::core::simd
```

Add `simd/math_avx2.cpp` to `BareCore` sources. Enable `/arch:AVX2` on MSVC.

- [ ] **Step 4: Run test to verify it passes**

Expected: PASS

- [ ] **Step 5: Write `learn/core/simd-math.md` stub**

Document: why AVX2, file locations, identity test as validation.

- [ ] **Step 6: Commit**

```bash
git commit -m "feat(core): add AVX2 mat4 multiply with tests"
```

---

### Task 3: Win32 Window

**Files:**
- Create: `engine/core/include/bare/core/window.hpp`
- Create: `engine/core/src/window.cpp`
- Create: `engine/core/tests/window_test.cpp`

- [ ] **Step 1: Write the failing window test**

```cpp
TEST_CASE("Window creates with title") {
    bare::core::WindowConfig cfg{ .title = "Test", .width = 800, .height = 600 };
    bare::core::Window win(cfg);
    CHECK(win.is_open() == true);
    CHECK(win.native_handle() != nullptr);
    win.poll_events();
}
```

- [ ] **Step 2: Run test — expect FAIL**

- [ ] **Step 3: Implement Win32 window**

```cpp
// engine/core/include/bare/core/window.hpp
#pragma once
#include <string>
#include <cstdint>

namespace bare::core {

struct WindowConfig {
    const char* title = "BareEngine";
    uint32_t width = 1280;
    uint32_t height = 720;
};

class Window {
public:
    explicit Window(const WindowConfig& cfg);
    ~Window();
    bool is_open() const;
    void* native_handle() const;
    void poll_events();
    uint32_t width() const;
    uint32_t height() const;
private:
    void* hwnd_ = nullptr;
    bool open_ = true;
    uint32_t width_, height_;
};

} // namespace bare::core
```

Link `user32.lib` and `gdi32.lib`.

- [ ] **Step 4: Run test — expect PASS**

- [ ] **Step 5: Commit**

```bash
git commit -m "feat(core): add Win32 window abstraction"
```

---

### Task 4: ECS World — Create and Query

**Files:**
- Create: `engine/ecs/include/bare/ecs/world.hpp`
- Create: `engine/ecs/src/world.cpp`
- Create: `engine/ecs/CMakeLists.txt`
- Create: `engine/ecs/tests/ecs_test.cpp`

- [ ] **Step 1: Write failing ECS test**

```cpp
#include "bare/ecs/world.hpp"

TEST_CASE("ECS create 3 entities with Transform") {
    bare::ecs::World world;
    bare::ecs::Transform t{};
    t.position = {1, 2, 3};
    auto e1 = world.create_entity();
    auto e2 = world.create_entity();
    auto e3 = world.create_entity();
    world.add_transform(e1, t);
    CHECK(world.entity_count() == 3);
    auto* tr = world.get_transform(e1);
    REQUIRE(tr != nullptr);
    CHECK(tr->position.x == doctest::Approx(1.0f));
}
```

- [ ] **Step 2: Run — expect FAIL**

- [ ] **Step 3: Implement minimal archetype ECS**

```cpp
// engine/ecs/include/bare/ecs/world.hpp
#pragma once
#include <cstdint>
#include <vector>
#include "bare/core/types.hpp"

namespace bare::ecs {

using EntityId = uint32_t;

struct Transform {
    bare::core::Vec3 position;
    bare::core::Vec3 scale{1, 1, 1};
};

class World {
public:
    EntityId create_entity();
    void add_transform(EntityId id, const Transform& t);
    Transform* get_transform(EntityId id);
    uint32_t entity_count() const;
    void tick(float dt);
private:
    std::vector<Transform> transforms_;
    std::vector<EntityId> entities_;
};

} // namespace bare::ecs
```

- [ ] **Step 4: Write 10K entity benchmark test**

```cpp
TEST_CASE("ECS 10K entities tick under 2ms") {
    bare::ecs::World world;
    for (uint32_t i = 0; i < 10000; ++i) {
        auto e = world.create_entity();
        world.add_transform(e, {});
    }
    auto start = std::chrono::high_resolution_clock::now();
    world.tick(0.016f);
    auto end = std::chrono::high_resolution_clock::now();
    auto ms = std::chrono::duration<float, std::milli>(end - start).count();
    CHECK(ms < 2.0f);
}
```

- [ ] **Step 5: Run all ECS tests — expect PASS**

- [ ] **Step 6: Commit**

```bash
git commit -m "feat(ecs): add archetype world with 10K tick benchmark"
```

---

### Task 5: Scene JSON Serialization

**Files:**
- Create: `engine/ecs/include/bare/ecs/scene_serializer.hpp`
- Create: `engine/ecs/src/scene_serializer.cpp`
- Create: `engine/ecs/tests/scene_serializer_test.cpp`
- Vendor: `third_party/nlohmann/json.hpp`

- [ ] **Step 1: Write failing round-trip test**

```cpp
TEST_CASE("Scene JSON round-trip preserves entity count") {
    bare::ecs::World world;
    world.create_entity();
    world.create_entity();
    bare::ecs::SceneSerializer ser;
    auto json = ser.to_json(world);
    bare::ecs::World loaded;
    ser.from_json(json, loaded);
    CHECK(loaded.entity_count() == 2);
}
```

- [ ] **Step 2: Run — expect FAIL**

- [ ] **Step 3: Implement serializer matching spec schema**

```cpp
// scene_serializer.cpp — minimal
nlohmann::json SceneSerializer::to_json(const World& world) {
    nlohmann::json j;
    j["version"] = 1;
    j["entities"] = nlohmann::json::array();
    for (uint32_t i = 0; i < world.entity_count(); ++i) {
        nlohmann::json e;
        e["id"] = i + 1;
        e["name"] = "Entity";
        e["components"] = nlohmann::json::object();
        j["entities"].push_back(e);
    }
    return j;
}
```

- [ ] **Step 4: Run — expect PASS**

- [ ] **Step 5: Commit**

```bash
git commit -m "feat(ecs): add JSON scene serializer"
```

---

### Task 6: IRenderDevice + DX12 Cube

**Files:**
- Create: `engine/render/include/bare/render/device.hpp`
- Create: `engine/render/src/dx12_device.cpp`
- Create: `engine/render/CMakeLists.txt`

- [ ] **Step 1: Write failing render smoke test (headless skip if no GPU)**

```cpp
TEST_CASE("DX12 device init") {
    bare::core::WindowConfig cfg{.title="R", .width=800, .height=600};
    bare::core::Window win(cfg);
    bare::render::RenderDesc desc{};
    desc.window_handle = win.native_handle();
    desc.width = 800;
    desc.height = 600;
    auto dev = bare::render::create_device(bare::render::Backend::DX12);
    REQUIRE(dev != nullptr);
    CHECK(dev->init(desc) == true);
    dev->begin_frame();
    dev->draw_mesh(/*default cube*/, bare::core::Mat4{}, 0);
    dev->end_frame();
}
```

- [ ] **Step 2: Run — expect FAIL**

- [ ] **Step 3: Implement DX12 forward pipeline with hardcoded cube**

Implement `IRenderDevice` interface from spec section 5.2. Link `d3d12.lib`, `dxgi.lib`, `d3dcompiler.lib`.

- [ ] **Step 4: Run — expect PASS (or SKIP on CI without GPU)**

- [ ] **Step 5: Write `learn/rendering/dx12-forward-pipeline.md`**

- [ ] **Step 6: Commit**

```bash
git commit -m "feat(render): add DX12 forward device with cube draw"
```

---

### Task 7: ImGui Editor Shell + Viewport

**Files:**
- Create: `editor/CMakeLists.txt`
- Create: `editor/shell/main.cpp`
- Create: `editor/shell/EditorApp.hpp`
- Create: `editor/shell/EditorApp.cpp`
- Vendor: `third_party/imgui/`

- [ ] **Step 1: Manual smoke test checklist (no autotest for GPU UI in M0)**

```
- [ ] Launch BareEditor.exe
- [ ] Docking layout visible: Hierarchy | Viewport | Inspector
- [ ] Viewport shows grid + cube at 60 FPS
- [ ] Window resizes without crash
```

- [ ] **Step 2: Implement EditorApp**

```cpp
// editor/shell/main.cpp
#include "EditorApp.hpp"

int main() {
    bare::editor::EditorApp app;
    if (!app.init()) return 1;
    while (app.is_running()) {
        app.frame();
    }
    return 0;
}
```

`EditorApp` creates Window, DX12 render target in viewport panel, ImGui docking pass.

- [ ] **Step 3: Run manual smoke — all checks pass**

- [ ] **Step 4: Write `learn/editor/imgui-docking.md`**

- [ ] **Step 5: Commit**

```bash
git commit -m "feat(editor): add ImGui docking shell with DX12 viewport"
```

---

### Task 8: CoreCLR Script Host

**Files:**
- Create: `engine/scripting/abi/bare_abi.h`
- Create: `engine/scripting/CoreCLRHost.hpp`
- Create: `engine/scripting/CoreCLRHost.cpp`
- Create: `engine/scripting/CMakeLists.txt`
- Create: `scripting/BareEngine.API/BareEngine.API.csproj`
- Create: `scripting/BareEngine.API/Behaviour.cs`
- Create: `samples/hello_script/HelloScript.cs`

- [ ] **Step 1: Write C# Behaviour base**

```csharp
// scripting/BareEngine.API/Behaviour.cs
namespace BareEngine.API;

public abstract class Behaviour
{
    public uint EntityId { get; internal set; }
    protected virtual void Awake() { }
    protected virtual void Update(float deltaTime) { }
    internal void InvokeAwake() => Awake();
    internal void InvokeUpdate(float dt) => Update(dt);
}
```

```csharp
// samples/hello_script/HelloScript.cs
using BareEngine.API;

public class HelloScript : Behaviour
{
    protected override void Awake() => System.Console.WriteLine("Hello from script");
}
```

- [ ] **Step 2: Implement CoreCLRHost using hostfxr**

Load `BareEngine.API.dll`, instantiate `HelloScript`, call `InvokeAwake`.

- [ ] **Step 3: Run integration test**

Run: `./build/editor/Debug/BareEditor.exe --test-script`

Expected stdout: `Hello from script`

- [ ] **Step 4: Commit**

```bash
git commit -m "feat(scripting): add CoreCLR host with Behaviour lifecycle"
```

---

### Task 9: Play Mode Snapshot

**Files:**
- Create: `editor/play_mode/Snapshot.hpp`
- Create: `editor/play_mode/Snapshot.cpp`
- Create: `editor/play_mode/PlayModeHost.hpp`
- Create: `editor/play_mode/PlayModeHost.cpp`
- Create: `editor/tests/snapshot_test.cpp`

- [ ] **Step 1: Write failing snapshot test**

```cpp
TEST_CASE("Play snapshot restores transform after stop") {
    bare::ecs::World edit_world;
    auto e = edit_world.create_entity();
    bare::ecs::Transform t{};
    t.position = {0, 0, 0};
    edit_world.add_transform(e, t);
    bare::editor::Snapshot snap;
    snap.capture(edit_world);
    auto* tr = edit_world.get_transform(e);
    tr->position.x = 99.0f;
    snap.restore(edit_world);
    CHECK(edit_world.get_transform(e)->position.x == doctest::Approx(0.0f));
}
```

- [ ] **Step 2: Run — expect FAIL**

- [ ] **Step 3: Implement Snapshot via JSON clone**

```cpp
void Snapshot::capture(const bare::ecs::World& world) {
    bare::ecs::SceneSerializer ser;
    data_ = ser.to_json(world).dump();
}
void Snapshot::restore(bare::ecs::World& world) {
    bare::ecs::SceneSerializer ser;
    ser.from_json(nlohmann::json::parse(data_), world);
}
```

- [ ] **Step 4: Wire Play/Stop buttons in EditorApp**

Play → capture snapshot → run runtime loop with scripts.  
Stop → restore snapshot → return to EDIT.

- [ ] **Step 5: Manual test**

```
- [ ] Edit entity transform in Play
- [ ] Press Stop
- [ ] Transform reverts to pre-Play value
```

- [ ] **Step 6: Write `learn/editor/edit-play-snapshot.md`**

- [ ] **Step 7: Commit**

```bash
git commit -m "feat(editor): add Play/Stop snapshot restore"
```

---

### Task 10: M0 Acceptance Verification

- [ ] **Step 1: Run full test suite**

```bash
cmake --build build --config Debug
ctest --test-dir build --output-on-failure
dotnet build scripting/BareEngine.sln
```

Expected: All C++ tests PASS

- [ ] **Step 2: Run M0 acceptance checklist from spec section 7**

| Check | Pass? |
|-------|-------|
| CMake + .NET build | |
| ImGui dock shell 60 FPS | |
| DX12 cube in viewport | |
| 10K ECS tick < 2ms | |
| Scene JSON round-trip | |
| CoreCLR script logs | |
| Play/Stop restore | |

- [ ] **Step 3: Update README.md with build instructions**

- [ ] **Step 4: Final commit**

```bash
git commit -m "docs: M0 foundation complete — build instructions and acceptance"
```

---

## M0 Complete — Next Plan

After M0 passes, create `docs/plans/2026-08-m1-core-editor.md` for:
- `.bareproj` project system
- Hierarchy / Inspector panels
- glTF import
- Transform gizmo