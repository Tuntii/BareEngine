#pragma once

#include <cstdint>
#include <memory>

#include "bare/core/types.hpp"

namespace bare::render {

enum class Backend { DX12, Vulkan };

using MeshHandle = uint32_t;
using MaterialHandle = uint32_t;
static constexpr MeshHandle kInvalidMeshHandle = UINT32_MAX;

struct MeshUploadVertex {
    float position[3];
    float color[4];
};

struct MeshUploadDesc {
    const MeshUploadVertex* vertices = nullptr;
    uint32_t vertex_count = 0;
    const uint16_t* indices = nullptr;
    uint32_t index_count = 0;
};

struct RenderDesc {
    void* window_handle = nullptr;
    uint32_t width = 0;
    uint32_t height = 0;
    Backend backend = Backend::DX12;
};

#ifdef _WIN32
struct Dx12BackendHandles {
    void* device = nullptr;
    void* command_queue = nullptr;
    void* command_list = nullptr;
    void* srv_descriptor_heap = nullptr;
    uint32_t num_frames_in_flight = 0;
};

struct SceneViewport {
    uint32_t x = 0;
    uint32_t y = 0;
    uint32_t width = 0;
    uint32_t height = 0;
};
#endif

class IRenderDevice {
public:
    virtual ~IRenderDevice() = default;

    virtual bool init(const RenderDesc& desc) = 0;
    virtual void begin_frame() = 0;
    virtual MeshHandle register_mesh(const MeshUploadDesc& desc) = 0;
    virtual void draw_mesh(MeshHandle mesh, const bare::core::Mat4& world, MaterialHandle mat) = 0;
    virtual void end_frame() = 0;
    virtual void resize(uint32_t w, uint32_t h) = 0;

#ifdef _WIN32
    virtual Dx12BackendHandles get_dx12_handles() const { return {}; }
    virtual void set_scene_viewport(const SceneViewport& viewport) { (void)viewport; }
    virtual void* get_command_list() { return nullptr; }
#endif
};

std::unique_ptr<IRenderDevice> create_device(Backend backend);

} // namespace bare::render