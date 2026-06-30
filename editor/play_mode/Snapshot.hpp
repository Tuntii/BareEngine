#pragma once

#include <string>

namespace bare::ecs {
class World;
}

namespace bare::editor {

class Snapshot {
public:
    void capture(const bare::ecs::World& world);
    void restore(bare::ecs::World& world);

private:
    std::string data_;
};

} // namespace bare::editor