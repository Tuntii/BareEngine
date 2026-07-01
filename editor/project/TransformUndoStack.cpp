#include "TransformUndoStack.hpp"

#include <cmath>

namespace bare::editor {

namespace {

bool vec3_equal(const bare::core::Vec3& a, const bare::core::Vec3& b, float epsilon) {
    return std::fabs(a.x - b.x) < epsilon && std::fabs(a.y - b.y) < epsilon &&
           std::fabs(a.z - b.z) < epsilon;
}

} // namespace

bool transforms_equal(const bare::ecs::Transform& a, const bare::ecs::Transform& b,
                      float epsilon) {
    return vec3_equal(a.position, b.position, epsilon) &&
           vec3_equal(a.rotation_euler, b.rotation_euler, epsilon) &&
           vec3_equal(a.scale, b.scale, epsilon);
}

void TransformUndoStack::clear() {
    undo_stack_.clear();
    redo_stack_.clear();
}

void TransformUndoStack::push_edit(bare::ecs::EntityId entity,
                                   const bare::ecs::Transform& before,
                                   const bare::ecs::Transform& after) {
    if (entity == bare::ecs::kInvalidEntity || transforms_equal(before, after)) {
        return;
    }

    undo_stack_.push_back({entity, before, after});
    redo_stack_.clear();
}

bool TransformUndoStack::undo(bare::ecs::World& world) {
    if (undo_stack_.empty()) {
        return false;
    }

    const TransformEdit edit = undo_stack_.back();
    undo_stack_.pop_back();

    if (!world.is_alive(edit.entity)) {
        return false;
    }

    bare::ecs::Transform* transform = world.get_transform(edit.entity);
    if (transform == nullptr) {
        return false;
    }

    const bare::ecs::Transform current = *transform;
    *transform = edit.before;
    redo_stack_.push_back({edit.entity, edit.before, current});
    return true;
}

bool TransformUndoStack::redo(bare::ecs::World& world) {
    if (redo_stack_.empty()) {
        return false;
    }

    const TransformEdit edit = redo_stack_.back();
    redo_stack_.pop_back();

    if (!world.is_alive(edit.entity)) {
        return false;
    }

    bare::ecs::Transform* transform = world.get_transform(edit.entity);
    if (transform == nullptr) {
        return false;
    }

    const bare::ecs::Transform current = *transform;
    *transform = edit.after;
    undo_stack_.push_back({edit.entity, current, edit.after});
    return true;
}

const TransformSnapshot* TransformUndoStack::peek_undo() const {
    if (undo_stack_.empty()) {
        return nullptr;
    }
    static TransformSnapshot snapshot{};
    snapshot.entity = undo_stack_.back().entity;
    snapshot.transform = undo_stack_.back().before;
    return &snapshot;
}

const TransformSnapshot* TransformUndoStack::peek_redo() const {
    if (redo_stack_.empty()) {
        return nullptr;
    }
    static TransformSnapshot snapshot{};
    snapshot.entity = redo_stack_.back().entity;
    snapshot.transform = redo_stack_.back().after;
    return &snapshot;
}

} // namespace bare::editor