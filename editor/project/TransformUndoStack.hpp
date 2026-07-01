#pragma once

#include <vector>

#include "bare/ecs/world.hpp"

namespace bare::editor {

struct TransformSnapshot {
    bare::ecs::EntityId entity = bare::ecs::kInvalidEntity;
    bare::ecs::Transform transform{};
};

class TransformUndoStack {
public:
    void clear();

    void push_edit(bare::ecs::EntityId entity, const bare::ecs::Transform& before,
                   const bare::ecs::Transform& after);

    bool can_undo() const { return !undo_stack_.empty(); }
    bool can_redo() const { return !redo_stack_.empty(); }

    bool undo(bare::ecs::World& world);
    bool redo(bare::ecs::World& world);

    const TransformSnapshot* peek_undo() const;
    const TransformSnapshot* peek_redo() const;

private:
    struct TransformEdit {
        bare::ecs::EntityId entity = bare::ecs::kInvalidEntity;
        bare::ecs::Transform before{};
        bare::ecs::Transform after{};
    };

    std::vector<TransformEdit> undo_stack_;
    std::vector<TransformEdit> redo_stack_;
};

bool transforms_equal(const bare::ecs::Transform& a, const bare::ecs::Transform& b,
                      float epsilon = 0.0001f);

} // namespace bare::editor