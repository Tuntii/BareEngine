#include "m4_checks.hpp"

#include <algorithm>
#include <filesystem>
#include <iostream>

#include "AssetCatalog.hpp"
#include "BareEditorModule.hpp"
#include "GltfSceneImport.hpp"
#include "PlayerDistBuild.hpp"
#include "Project.hpp"
#include "TransformUndoStack.hpp"
#include "bare/core/window.hpp"
#include "bare/render/device.hpp"

namespace {

#ifndef CMAKE_SOURCE_DIR
#define CMAKE_SOURCE_DIR "."
#endif

#ifndef BARE_PLAYER_EXE_PATH
#define BARE_PLAYER_EXE_PATH ""
#endif

bool verify_packaged_project_load(const std::filesystem::path& bareproj_path) {
    bare::editor::Project packaged;
    bare::ecs::World world;
    return std::filesystem::exists(bareproj_path) && packaged.open(bareproj_path) &&
           packaged.load_scene(world);
}

} // namespace

int run_m4_integration_checks() {
    int failures = 0;
    auto pass = [&](const char* marker) { std::cout << marker << '\n'; };
    auto fail = [&](const char* marker) {
        std::cout << marker << '\n';
        ++failures;
    };

    const std::filesystem::path temp_root =
        std::filesystem::temp_directory_path() / "bareengine_m4_integration";
    std::error_code ec;
    std::filesystem::remove_all(temp_root, ec);

    bare::editor::Project project;
    if (!project.create_new(temp_root, "M4Project")) {
        fail("[FAIL] criterion1_asset_browser_place");
        return 1;
    }

    const std::filesystem::path fixture =
        std::filesystem::path(CMAKE_SOURCE_DIR) / "tests" / "fixtures" / "triangle.gltf";
    const std::filesystem::path fixture_bin =
        std::filesystem::path(CMAKE_SOURCE_DIR) / "tests" / "fixtures" / "triangle.bin";
    const std::filesystem::path asset_dest = project.assets_path() / "triangle.gltf";
    const std::filesystem::path bin_dest = project.assets_path() / "triangle.bin";
    std::filesystem::create_directories(project.assets_path(), ec);
    std::filesystem::copy_file(fixture, asset_dest,
                               std::filesystem::copy_options::overwrite_existing, ec);
    std::filesystem::copy_file(fixture_bin, bin_dest,
                               std::filesystem::copy_options::overwrite_existing, ec);

    std::vector<bare::editor::AssetEntry> assets;
    if (!bare::editor::enumerate_project_assets(project, assets) || assets.empty()) {
        fail("[FAIL] criterion1_asset_browser_place");
    } else {
        const auto gltf_it = std::find_if(
            assets.begin(), assets.end(), [](const bare::editor::AssetEntry& entry) {
                return entry.kind == bare::editor::AssetKind::Gltf;
            });
        if (gltf_it == assets.end()) {
            fail("[FAIL] criterion1_asset_browser_place");
        } else {
            bare::editor::AssetThumbnailInfo thumbnail{};
            std::string thumb_error;
            if (!bare::editor::query_asset_thumbnail(project, *gltf_it, thumbnail, thumb_error) ||
                !thumbnail.supported || thumbnail.vertex_count == 0) {
                fail("[FAIL] criterion1_asset_browser_place");
            } else {
                bare::ecs::World world;
                bare::editor::GltfImportResult placement{};
                std::string place_error;
                if (!bare::editor::place_asset_in_scene(project, world, *gltf_it, nullptr,
                                                        placement, place_error) ||
                    placement.entity == bare::ecs::kInvalidEntity ||
                    world.get_mesh_renderer(placement.entity) == nullptr) {
                    fail("[FAIL] criterion1_asset_browser_place");
                } else {
                    pass("[PASS] criterion1_asset_browser_place");
                }
            }
        }
    }

    bare::editor::EditorModuleRegistry registry;
    registry.register_builtin_modules();
    if (!registry.has_module("rpg") || registry.find_module("rpg") == nullptr) {
        fail("[FAIL] criterion2_rpg_plugin_load");
    } else {
        pass("[PASS] criterion2_rpg_plugin_load");
    }

    bare::ecs::World undo_world;
    const auto entity = undo_world.create_entity("UndoTest");
    bare::ecs::Transform initial{};
    initial.position = {1.0f, 2.0f, 3.0f};
    initial.scale = {1.0f, 1.0f, 1.0f};
    undo_world.add_transform(entity, initial);

    bare::ecs::Transform edited = initial;
    edited.position = {4.0f, 5.0f, 6.0f};
    edited.scale = {2.0f, 2.0f, 2.0f};
    if (bare::ecs::Transform* live = undo_world.get_transform(entity)) {
        *live = edited;
    }

    bare::editor::TransformUndoStack undo_stack;
    undo_stack.push_edit(entity, initial, edited);
    if (!undo_stack.can_undo() || !undo_stack.undo(undo_world)) {
        fail("[FAIL] criterion3_transform_undo_redo");
    } else {
        const bare::ecs::Transform* after_undo = undo_world.get_transform(entity);
        if (after_undo == nullptr ||
            !bare::editor::transforms_equal(*after_undo, initial)) {
            fail("[FAIL] criterion3_transform_undo_redo");
        } else if (!undo_stack.can_redo() || !undo_stack.redo(undo_world)) {
            fail("[FAIL] criterion3_transform_undo_redo");
        } else {
            const bare::ecs::Transform* after_redo = undo_world.get_transform(entity);
            if (after_redo == nullptr ||
                !bare::editor::transforms_equal(*after_redo, edited)) {
                fail("[FAIL] criterion3_transform_undo_redo");
            } else {
                pass("[PASS] criterion3_transform_undo_redo");
            }
        }
    }

    if (!project.save_scene(undo_world) || !project.save()) {
        fail("[FAIL] criterion4_dist_player_build");
        return failures > 0 ? 1 : 0;
    }

    const std::filesystem::path bareplayer_exe = BARE_PLAYER_EXE_PATH;
    if (bareplayer_exe.empty() || !std::filesystem::exists(bareplayer_exe)) {
        fail("[FAIL] criterion4_dist_player_build");
        return failures > 0 ? 1 : 0;
    }

    bare::editor::PlayerDistResult dist_result{};
    std::string dist_error;
    const std::filesystem::path dist_root = temp_root / "dist";
    if (!bare::editor::build_player_dist(project, bareplayer_exe, dist_root, dist_result,
                                         dist_error) ||
        !dist_result.success || !std::filesystem::exists(dist_result.player_exe)) {
        fail("[FAIL] criterion4_dist_player_build");
    } else {
        const std::filesystem::path packaged_bareproj =
            dist_result.dist_root / "project" / (project.data().name + ".bareproj");
        const std::filesystem::path manifest =
            dist_result.dist_root / "player_dist_manifest.txt";
        if (!verify_packaged_project_load(packaged_bareproj) ||
            !std::filesystem::exists(manifest)) {
            fail("[FAIL] criterion4_dist_player_build");
        } else {
            pass("[PASS] criterion4_dist_player_build");
        }
    }

    return failures > 0 ? 1 : 0;
}