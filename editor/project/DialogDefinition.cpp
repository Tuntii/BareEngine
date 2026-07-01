#include "DialogDefinition.hpp"

#include <fstream>

#include "nlohmann/json.hpp"

namespace bare::editor {

bool DialogDefinitionIO::load(const std::filesystem::path& path, DialogDefinition& out_dialog,
                               std::string& out_error) const {
    std::ifstream file(path);
    if (!file.is_open()) {
        out_error = "Failed to open dialog file";
        return false;
    }

    nlohmann::json j;
    try {
        file >> j;
    } catch (const std::exception&) {
        out_error = "Invalid dialog JSON";
        return false;
    }

    out_dialog = {};
    out_dialog.dialog_id = j.value("dialog_id", "");
    out_dialog.root_node_id = j.value("root_node", "");
    if (!j.contains("nodes") || !j["nodes"].is_array()) {
        return !out_dialog.dialog_id.empty();
    }

    for (const auto& node_json : j["nodes"]) {
        DialogNode node{};
        node.id = node_json.value("id", "");
        node.text = node_json.value("text", "");
        if (node_json.contains("choices") && node_json["choices"].is_array()) {
            for (const auto& choice_json : node_json["choices"]) {
                DialogChoice choice{};
                choice.text = choice_json.value("text", "");
                choice.next_node_id = choice_json.value("next", "");
                node.choices.push_back(choice);
            }
        }
        out_dialog.nodes.push_back(node);
    }
    return !out_dialog.dialog_id.empty();
}

bool DialogDefinitionIO::save(const std::filesystem::path& path, const DialogDefinition& dialog,
                               std::string& out_error) const {
    nlohmann::json j;
    j["dialog_id"] = dialog.dialog_id;
    j["root_node"] = dialog.root_node_id;
    j["nodes"] = nlohmann::json::array();
    for (const DialogNode& node : dialog.nodes) {
        nlohmann::json node_json;
        node_json["id"] = node.id;
        node_json["text"] = node.text;
        node_json["choices"] = nlohmann::json::array();
        for (const DialogChoice& choice : node.choices) {
            node_json["choices"].push_back({{"text", choice.text}, {"next", choice.next_node_id}});
        }
        j["nodes"].push_back(node_json);
    }

    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);

    std::ofstream file(path);
    if (!file.is_open()) {
        out_error = "Failed to write dialog file";
        return false;
    }
    file << j.dump(2);
    return true;
}

const DialogNode* find_dialog_node(const DialogDefinition& dialog, const std::string& node_id) {
    for (const DialogNode& node : dialog.nodes) {
        if (node.id == node_id) {
            return &node;
        }
    }
    return nullptr;
}

} // namespace bare::editor