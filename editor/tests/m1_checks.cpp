#include "m1_checks.hpp"

#include <cmath>
#include <filesystem>
#include <iostream>

#include "GltfSceneImport.hpp"
#include "SceneEntityDraw.hpp"
#include "PlayModeHost.hpp"
#include "Project.hpp"
#include "ScriptRuntime.hpp"
#include "bare/core/window.hpp"
#include "bare/ecs/scene_serializer.hpp"
#include "bare/ecs/world.hpp"
#include "bare/render/device.hpp"

namespace {

bool transform_near(const bare::ecs::Transform& a, const bare::ecs::Transform& b) {
    return std::fabs(a.position.x - b.position.x) < 0.001f &&
           std::fabs(a.position.y - b.position.y) < 0.001f &&
           std::fabs(a.position.z - b.position.z) < 0.001f &&
           std::fabs(a.scale.x - b.scale.x) < 0.001f;
}

} // namespace

int run_m1_integration_checks() {
    int failures = 0;
    auto pass = [&](const char* marker) { std::cout << marker << '\n'; };
    auto fail = [&](const char* marker) {
        std::cout << marker << '\n';
        ++failures;
    };

    const std::filesystem::path temp_root =
        std::filesystem::temp_directory_path() / "bareengine_m1_integration";
    std::error_code ec;
    std::filesystem::remove_all(temp_root, ec);

    bare::editor::Project project;
    if (!project.create_new(temp_root, "M1Project")) {
        fail("[FAIL] criterion1_project_roundtrip");
        return 1;
    }

    bare::ecs::World world;
    const auto parent = world.create_entity("Parent");
    const auto child = world.create_entity("Child");
    bare::ecs::Transform parent_transform{};
    parent_transform.position = {1.0f, 0.0f, 0.0f};
    bare::ecs::Transform child_transform{};
    child_transform.position = {0.5f, 0.25f, 0.0f};
    child_transform.scale = {2.0f, 2.0f, 2.0f};
    world.add_transform(parent, parent_transform);
    world.add_transform(child, child_transform);
    world.set_parent(child, parent);

    if (!project.save_scene(world) || !project.save()) {
        fail("[FAIL] criterion1_project_roundtrip");
        return 1;
    }

    bare::editor::Project reopened;
    bare::ecs::World loaded;
    if (!reopened.open(temp_root / "M1Project.bareproj") || !reopened.load_scene(loaded) ||
        loaded.entity_count() != 2) {
        fail("[FAIL] criterion1_project_roundtrip");
    } else {
        const auto parent_id = loaded.find_entity_by_name("Parent");
        const auto child_id = loaded.find_entity_by_name("Child");
        const bare::ecs::Transform* parent_loaded = loaded.get_transform(parent_id);
        const bare::ecs::Transform* child_loaded = loaded.get_transform(child_id);
        if (parent_id == bare::ecs::kInvalidEntity || child_id == bare::ecs::kInvalidEntity ||
            loaded.get_parent(child_id) != parent_id || parent_loaded == nullptr ||
            child_loaded == nullptr) {
            fail("[FAIL] criterion1_project_roundtrip");
        } else if (
            !transform_near(*parent_loaded, parent_transform) ||
            !transform_near(*child_loaded, child_transform)) {
            fail("[FAIL] criterion1_project_roundtrip");
        } else {
            pass("[PASS] criterion1_project_roundtrip");
        }
    }

    bare::ecs::World hierarchy_world;
    const auto root = hierarchy_world.create_entity("Root");
    const auto movable = hierarchy_world.create_entity("Movable");
    hierarchy_world.add_transform(root, {});
    bare::ecs::Transform movable_transform{};
    movable_transform.scale = {2.0f, 2.0f, 2.0f};
    hierarchy_world.add_transform(movable, movable_transform);
    hierarchy_world.set_parent(movable, root);

    if (bare::ecs::Transform* updated = hierarchy_world.get_transform(movable)) {
        updated->position.x = 3.5f;
        updated->scale.x = 4.0f;
    }

    const bare::ecs::Transform* mutated = hierarchy_world.get_transform(movable);
    if (mutated != nullptr && mutated->position.x == 3.5f && mutated->scale.x == 4.0f &&
        hierarchy_world.get_parent(movable) == root) {
        pass("[PASS] criterion2_hierarchy_transform");
    } else {
        fail("[FAIL] criterion2_hierarchy_transform");
    }

#ifndef CMAKE_SOURCE_DIR
#define CMAKE_SOURCE_DIR "."
#endif
    const std::filesystem::path fixture =
        std::filesystem::path(CMAKE_SOURCE_DIR) / "tests" / "fixtures" / "triangle.gltf";

    bare::core::WindowConfig window_cfg{.title = "M1", .width = 64, .height = 64};
    bare::core::Window window(window_cfg);
    bare::render::RenderDesc render_desc{};
    render_desc.window_handle = window.native_handle();
    render_desc.width = 64;
    render_desc.height = 64;
    auto render_device = bare::render::create_device(bare::render::Backend::DX12);

    bare::ecs::World mesh_world;
    bare::editor::GltfImportResult import_result{};
    std::string import_error;
    bool gltf_ok = render_device != nullptr && render_device->init(render_desc);
    if (gltf_ok) {
        gltf_ok = bare::editor::import_gltf_into_scene(project, mesh_world, fixture,
                                                       render_device.get(), import_result,
                                                       import_error);
    }

    bare::ecs::SceneSerializer serializer;
    const auto scene_json = serializer.to_json(mesh_world);
    bare::ecs::World mesh_loaded;
    serializer.from_json(scene_json, mesh_loaded);

    const bare::ecs::EntityId triangle_id = mesh_loaded.find_entity_by_name("triangle");
    const bare::ecs::MeshRenderer* loaded_mesh =
        triangle_id != bare::ecs::kInvalidEntity ? mesh_loaded.get_mesh_renderer(triangle_id)
                                                 : nullptr;
    const auto transform_only = mesh_world.create_entity("TransformOnly");
    mesh_world.add_transform(transform_only, {});

    bare::render::MeshHandle empty_draw_handle = bare::render::kInvalidMeshHandle;
    bare::render::MeshHandle mesh_draw_handle = bare::render::kInvalidMeshHandle;
    const bool draws_empty =
        bare::editor::resolve_entity_mesh_draw(mesh_world, transform_only, empty_draw_handle);
    const bool draws_mesh = bare::editor::resolve_entity_mesh_draw(
        mesh_world, import_result.entity, mesh_draw_handle);

    if (!gltf_ok || import_result.mesh_handle == bare::render::kInvalidMeshHandle ||
        loaded_mesh == nullptr || loaded_mesh->asset_path != "assets/triangle.gltf" ||
        loaded_mesh->mesh_handle != bare::ecs::kUnloadedMeshHandle || draws_empty ||
        !draws_mesh || mesh_draw_handle == bare::render::kInvalidMeshHandle) {
        fail("[FAIL] criterion3_gltf_mesh_entity");
    } else {
        pass("[PASS] criterion3_gltf_mesh_entity");
    }

#ifndef BARE_SCRIPTING_OUTPUT_DIR
#define BARE_SCRIPTING_OUTPUT_DIR "build/scripting"
#endif
    bare::scripting::ScriptRuntime runtime;
    bare::editor::PlayModeHost play_host;
    play_host.set_script_runtime(&runtime);
    if (!runtime.initialize(BARE_SCRIPTING_OUTPUT_DIR)) {
        fail("[FAIL] criterion4_play_stop_restore");
        runtime.shutdown();
        return failures > 0 ? 1 : 0;
    }

    bare::ecs::World play_world;
    const auto scripted = play_world.create_entity("Player");
    bare::ecs::Transform play_transform{};
    play_world.add_transform(scripted, play_transform);
    bare::ecs::ScriptComponent script{};
    script.type_name = "MoveScript";
    play_world.add_script(scripted, script);

    play_host.start(play_world);
    play_host.update(play_world, 0.5f);
    const float moved_x = play_world.get_transform(scripted)->position.x;
    play_host.stop(play_world);
    const float restored_x = play_world.get_transform(scripted)->position.x;

    if (moved_x > 0.0f && restored_x == 0.0f) {
        pass("[PASS] criterion4_play_stop_restore");
    } else {
        fail("[FAIL] criterion4_play_stop_restore");
    }

    runtime.shutdown();
    return failures > 0 ? 1 : 0;
}