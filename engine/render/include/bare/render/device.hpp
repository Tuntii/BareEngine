#pragma once

#include <cstdint>
#include <memory>

#include "bare/core/types.hpp"

namespace bare::render {

enum class Backend { DX12, Vulkan };

using MeshHandle = uint32_t;
using MaterialHandle = uint32_t;

struct RenderDesc {
    void* window_handle = nullptr;
    uint32_t width = 0;
    uint32_t height = 0;
    Backend backend = Backend::DX12;
};

class IRenderDevice {
public:
    virtual ~IRenderDevice() = default;

    virtual bool init(const RenderDesc& desc) = 0;
    virtual void begin_frame() = 0;
    virtual void draw_mesh(MeshHandle mesh, const bare::core::Mat4& world, MaterialHandle mat) = 0;
    virtual void end_frame() = 0;
    virtual void resize(uint32_t w, uint32_t h) = 0;
};

std::unique_ptr<IRenderDevice> create_device(Backend backend);

} // namespace bare::render