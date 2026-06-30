#include "m1_checks.hpp"

#include <filesystem>
#include <iostream>

#include "PlayModeHost.hpp"
#include "Project.hpp"
#include "ScriptRuntime.hpp"
#include "bare/asset/gltf_importer.hpp"
#include "bare/ecs/scene_serializer.hpp"
#include "bare/ecs/world.hpp"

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
    world.add_transform(parent, parent_transform);
    world.add_transform(child, {});
    world.set_parent(child, parent);

    if (!project.save_scene(world) || !project.save()) {
        fail("[FAIL] criterion1_project_roundtrip");
        return 1;
    }

    bare::editor::Project reopened;
    bare::ecs::World loaded;
    if (!reopened.open(temp_root / "M1Project.bareproj") || !reopened.load_scene(loaded) ||
        loaded.entity_count() != 2 || loaded.get_parent(1) != 0 ||
        loaded.get_name(0) != "Parent") {
        fail("[FAIL] criterion1_project_roundtrip");
    } else {
        pass("[PASS] criterion1_project_roundtrip");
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
    const std::filesystem::path asset_copy = project.assets_path() / "triangle.gltf";
    const std::filesystem::path bin_copy = project.assets_path() / "triangle.bin";
    std::filesystem::create_directories(project.assets_path(), ec);
    std::filesystem::copy_file(fixture, asset_copy, std::filesystem::copy_options::overwrite_existing,
                               ec);
    std::filesystem::copy_file(fixture.parent_path() / "triangle.bin", bin_copy,
                               std::filesystem::copy_options::overwrite_existing, ec);

    bare::asset::GltfImporter importer;
    std::string import_error;
    const auto mesh_data = importer.import_file(asset_copy, import_error);
    const auto mesh_entity = world.create_entity("Triangle");
    world.add_transform(mesh_entity, {});
    bare::ecs::MeshRenderer mesh_renderer{};
    mesh_renderer.asset_path = "assets/triangle.gltf";
    world.add_mesh_renderer(mesh_entity, mesh_renderer);

    bare::ecs::SceneSerializer serializer;
    const auto scene_json = serializer.to_json(world);
    bare::ecs::World mesh_loaded;
    serializer.from_json(scene_json, mesh_loaded);

    const bare::ecs::MeshRenderer* loaded_mesh = mesh_loaded.get_mesh_renderer(mesh_entity);
    if (!mesh_data.has_value() || mesh_data->vertices.empty() || loaded_mesh == nullptr ||
        loaded_mesh->asset_path != "assets/triangle.gltf") {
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