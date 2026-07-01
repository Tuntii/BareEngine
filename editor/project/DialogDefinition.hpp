#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace bare::editor {

struct DialogChoice {
    std::string text;
    std::string next_node_id;
};

struct DialogNode {
    std::string id;
    std::string text;
    std::vector<DialogChoice> choices;
};

struct DialogDefinition {
    std::string dialog_id;
    std::string root_node_id;
    std::vector<DialogNode> nodes;
};

class DialogDefinitionIO {
public:
    bool load(const std::filesystem::path& path, DialogDefinition& out_dialog,
              std::string& out_error) const;
    bool save(const std::filesystem::path& path, const DialogDefinition& dialog,
              std::string& out_error) const;
};

const DialogNode* find_dialog_node(const DialogDefinition& dialog, const std::string& node_id);

} // namespace bare::editor