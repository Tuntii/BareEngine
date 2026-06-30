#include "bare/render/device.hpp"

#include "bare/core/simd_math.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <d3d12.h>
#include <d3dcompiler.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <cmath>
#include <cstring>
#include <memory>
#include <vector>

namespace bare::render {
namespace {

using Microsoft::WRL::ComPtr;

constexpr uint32_t k_frame_count = 2;
constexpr uint32_t k_srv_heap_size = 64;
constexpr float k_clear_color[4] = {0.1f, 0.1f, 0.1f, 1.0f};

struct Vertex {
    float position[3];
    float color[4];
};

struct alignas(256) TransformConstants {
    float world_view_proj[16];
};

const Vertex k_cube_vertices[] = {
    {{-0.5f, -0.5f, -0.5f}, {1.0f, 0.0f, 0.0f, 1.0f}},
    {{-0.5f, 0.5f, -0.5f}, {0.0f, 1.0f, 0.0f, 1.0f}},
    {{0.5f, 0.5f, -0.5f}, {0.0f, 0.0f, 1.0f, 1.0f}},
    {{0.5f, -0.5f, -0.5f}, {1.0f, 1.0f, 0.0f, 1.0f}},
    {{-0.5f, -0.5f, 0.5f}, {1.0f, 0.0f, 1.0f, 1.0f}},
    {{-0.5f, 0.5f, 0.5f}, {0.0f, 1.0f, 1.0f, 1.0f}},
    {{0.5f, 0.5f, 0.5f}, {1.0f, 1.0f, 1.0f, 1.0f}},
    {{0.5f, -0.5f, 0.5f}, {0.5f, 0.5f, 0.5f, 1.0f}},
};

const uint16_t k_cube_indices[] = {
    0, 1, 2, 0, 2, 3, 4, 6, 5, 4, 7, 6, 4, 5, 1, 4, 1, 0,
    3, 2, 6, 3, 6, 7, 1, 5, 6, 1, 6, 2, 4, 0, 3, 4, 3, 7,
};

const char* k_vs_source = R"(
cbuffer Transform : register(b0) {
    row_major float4x4 worldViewProj;
};

struct VSInput {
    float3 pos : POSITION;
    float4 color : COLOR;
};

struct VSOutput {
    float4 pos : SV_POSITION;
    float4 color : COLOR;
};

VSOutput main(VSInput input) {
    VSOutput output;
    output.pos = mul(float4(input.pos, 1.0f), worldViewProj);
    output.color = input.color;
    return output;
}
)";

const char* k_ps_source = R"(
struct PSInput {
    float4 pos : SV_POSITION;
    float4 color : COLOR;
};

float4 main(PSInput input) : SV_TARGET {
    return input.color;
}
)";

core::Mat4 identity_matrix() {
    core::Mat4 m{};
    m.m[0] = m.m[5] = m.m[10] = m.m[15] = 1.0f;
    return m;
}

core::Mat4 perspective_matrix(float fov_y_radians, float aspect, float near_z, float far_z) {
    const float f = 1.0f / std::tan(fov_y_radians * 0.5f);
    core::Mat4 m{};
    m.m[0] = f / aspect;
    m.m[5] = f;
    m.m[10] = far_z / (far_z - near_z);
    m.m[11] = 1.0f;
    m.m[14] = -(near_z * far_z) / (far_z - near_z);
    return m;
}

core::Mat4 look_at_matrix(const core::Vec3& eye, const core::Vec3& target, const core::Vec3& up) {
    const core::Vec3 z_axis{
        eye.x - target.x,
        eye.y - target.y,
        eye.z - target.z,
    };
    const float z_len = std::sqrt(z_axis.x * z_axis.x + z_axis.y * z_axis.y + z_axis.z * z_axis.z);
    const core::Vec3 z_norm{
        z_axis.x / z_len,
        z_axis.y / z_len,
        z_axis.z / z_len,
    };

    const core::Vec3 x_axis{
        up.y * z_norm.z - up.z * z_norm.y,
        up.z * z_norm.x - up.x * z_norm.z,
        up.x * z_norm.y - up.y * z_norm.x,
    };
    const float x_len = std::sqrt(x_axis.x * x_axis.x + x_axis.y * x_axis.y + x_axis.z * x_axis.z);
    const core::Vec3 x_norm{
        x_axis.x / x_len,
        x_axis.y / x_len,
        x_axis.z / x_len,
    };

    const core::Vec3 y_norm{
        z_norm.y * x_norm.z - z_norm.z * x_norm.y,
        z_norm.z * x_norm.x - z_norm.x * x_norm.z,
        z_norm.x * x_norm.y - z_norm.y * x_norm.x,
    };

    core::Mat4 m = identity_matrix();
    m.m[0] = x_norm.x;
    m.m[1] = y_norm.x;
    m.m[2] = z_norm.x;
    m.m[4] = x_norm.y;
    m.m[5] = y_norm.y;
    m.m[6] = z_norm.y;
    m.m[8] = x_norm.z;
    m.m[9] = y_norm.z;
    m.m[10] = z_norm.z;
    m.m[12] = -(x_norm.x * eye.x + x_norm.y * eye.y + x_norm.z * eye.z);
    m.m[13] = -(y_norm.x * eye.x + y_norm.y * eye.y + y_norm.z * eye.z);
    m.m[14] = -(z_norm.x * eye.x + z_norm.y * eye.y + z_norm.z * eye.z);
    return m;
}

void copy_matrix(float* dst, const core::Mat4& src) {
    std::memcpy(dst, src.m, sizeof(src.m));
}

bool compile_shader(const char* source, const char* entry, const char* profile,
                    ComPtr<ID3DBlob>& out_blob) {
    ComPtr<ID3DBlob> errors;
    const HRESULT hr = D3DCompile(source, std::strlen(source), nullptr, nullptr, nullptr, entry,
                                  profile, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &out_blob, &errors);
    return SUCCEEDED(hr);
}

void transition_resource(ID3D12GraphicsCommandList* command_list, ID3D12Resource* resource,
                         D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = resource;
    barrier.Transition.StateBefore = before;
    barrier.Transition.StateAfter = after;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    command_list->ResourceBarrier(1, &barrier);
}

struct GpuMesh {
    ComPtr<ID3D12Resource> vertex_buffer;
    ComPtr<ID3D12Resource> index_buffer;
    uint32_t vertex_stride = sizeof(Vertex);
    uint32_t vertex_buffer_size = 0;
    uint32_t index_count = 0;
};

class Dx12Device final : public IRenderDevice {
public:
    ~Dx12Device() override {
        wait_for_gpu();
        if (fence_event_ != nullptr) {
            CloseHandle(fence_event_);
            fence_event_ = nullptr;
        }
    }

    bool init(const RenderDesc& desc) override {
        if (desc.window_handle == nullptr || desc.width == 0 || desc.height == 0) {
            return false;
        }

        hwnd_ = static_cast<HWND>(desc.window_handle);
        width_ = desc.width;
        height_ = desc.height;

        if (!create_device()) {
            return false;
        }
        if (!create_command_objects()) {
            return false;
        }
        if (!create_swap_chain()) {
            return false;
        }
        if (!create_render_targets()) {
            return false;
        }
        if (!create_depth_stencil()) {
            return false;
        }
        if (!create_root_signature_and_pso()) {
            return false;
        }
        if (!create_default_mesh()) {
            return false;
        }
        if (!create_constant_buffer()) {
            return false;
        }
        if (!create_srv_descriptor_heap()) {
            return false;
        }

        update_view_projection();
        update_viewport_scissor();
        initialized_ = true;
        return true;
    }

    Dx12BackendHandles get_dx12_handles() const override {
        Dx12BackendHandles handles{};
        handles.device = static_cast<void*>(device_.Get());
        handles.command_queue = static_cast<void*>(command_queue_.Get());
        handles.command_list = static_cast<void*>(command_list_.Get());
        handles.srv_descriptor_heap = static_cast<void*>(srv_heap_.Get());
        handles.num_frames_in_flight = k_frame_count;
        return handles;
    }

    void set_scene_viewport(const SceneViewport& viewport) override {
        scene_viewport_ = viewport;
        has_scene_viewport_ =
            viewport.width > 0 && viewport.height > 0;
    }

    void* get_command_list() override {
        return command_list_.Get();
    }

    void begin_frame() override {
        if (!initialized_) {
            return;
        }

        wait_for_frame(frame_index_);

        HRESULT hr = command_allocators_[frame_index_]->Reset();
        if (FAILED(hr)) {
            return;
        }

        hr = command_list_->Reset(command_allocators_[frame_index_].Get(), pipeline_state_.Get());
        if (FAILED(hr)) {
            return;
        }

        ID3D12Resource* back_buffer = render_targets_[frame_index_].Get();
        const D3D12_RESOURCE_STATES back_buffer_before =
            has_presented_ ? D3D12_RESOURCE_STATE_PRESENT : D3D12_RESOURCE_STATE_COMMON;
        transition_resource(command_list_.Get(), back_buffer, back_buffer_before,
                            D3D12_RESOURCE_STATE_RENDER_TARGET);

        const D3D12_CPU_DESCRIPTOR_HANDLE rtv_handle =
            rtv_heap_->GetCPUDescriptorHandleForHeapStart();
        const D3D12_CPU_DESCRIPTOR_HANDLE rtv =
            {rtv_handle.ptr + static_cast<SIZE_T>(frame_index_) * rtv_descriptor_size_};
        const D3D12_CPU_DESCRIPTOR_HANDLE dsv = dsv_heap_->GetCPUDescriptorHandleForHeapStart();

        command_list_->OMSetRenderTargets(1, &rtv, FALSE, &dsv);
        command_list_->ClearRenderTargetView(rtv, k_clear_color, 0, nullptr);
        command_list_->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

        if (has_scene_viewport_) {
            scene_viewport_state_.TopLeftX = static_cast<LONG>(scene_viewport_.x);
            scene_viewport_state_.TopLeftY = static_cast<LONG>(scene_viewport_.y);
            scene_viewport_state_.Width = static_cast<float>(scene_viewport_.width);
            scene_viewport_state_.Height = static_cast<float>(scene_viewport_.height);
            scene_viewport_state_.MinDepth = 0.0f;
            scene_viewport_state_.MaxDepth = 1.0f;

            scene_scissor_state_.left = static_cast<LONG>(scene_viewport_.x);
            scene_scissor_state_.top = static_cast<LONG>(scene_viewport_.y);
            scene_scissor_state_.right =
                static_cast<LONG>(scene_viewport_.x + scene_viewport_.width);
            scene_scissor_state_.bottom =
                static_cast<LONG>(scene_viewport_.y + scene_viewport_.height);

            command_list_->RSSetViewports(1, &scene_viewport_state_);
            command_list_->RSSetScissorRects(1, &scene_scissor_state_);
        } else {
            command_list_->RSSetViewports(1, &viewport_);
            command_list_->RSSetScissorRects(1, &scissor_);
        }
        command_list_->SetGraphicsRootSignature(root_signature_.Get());
        command_list_->SetPipelineState(pipeline_state_.Get());
        command_list_->SetGraphicsRootConstantBufferView(
            0, constant_buffer_->GetGPUVirtualAddress() + frame_index_ * 256);

        command_list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    }

    MeshHandle register_mesh(const MeshUploadDesc& desc) override {
        if (!device_ || desc.vertices == nullptr || desc.indices == nullptr ||
            desc.vertex_count == 0 || desc.index_count == 0) {
            return kInvalidMeshHandle;
        }

        GpuMesh gpu_mesh{};
        gpu_mesh.vertex_stride = sizeof(Vertex);
        gpu_mesh.vertex_buffer_size = desc.vertex_count * sizeof(Vertex);
        gpu_mesh.index_count = desc.index_count;

        std::vector<Vertex> vertices(desc.vertex_count);
        for (uint32_t i = 0; i < desc.vertex_count; ++i) {
            std::memcpy(vertices[i].position, desc.vertices[i].position, sizeof(float) * 3);
            std::memcpy(vertices[i].color, desc.vertices[i].color, sizeof(float) * 4);
        }

        if (!create_upload_buffer(vertices.size() * sizeof(Vertex), gpu_mesh.vertex_buffer)) {
            return kInvalidMeshHandle;
        }
        if (!create_upload_buffer(desc.index_count * sizeof(uint16_t), gpu_mesh.index_buffer)) {
            return kInvalidMeshHandle;
        }

        void* mapped = nullptr;
        if (FAILED(gpu_mesh.vertex_buffer->Map(0, nullptr, &mapped))) {
            return kInvalidMeshHandle;
        }
        std::memcpy(mapped, vertices.data(), vertices.size() * sizeof(Vertex));
        gpu_mesh.vertex_buffer->Unmap(0, nullptr);

        if (FAILED(gpu_mesh.index_buffer->Map(0, nullptr, &mapped))) {
            return kInvalidMeshHandle;
        }
        std::memcpy(mapped, desc.indices, desc.index_count * sizeof(uint16_t));
        gpu_mesh.index_buffer->Unmap(0, nullptr);

        const MeshHandle handle = static_cast<MeshHandle>(meshes_.size());
        meshes_.push_back(std::move(gpu_mesh));
        return handle;
    }

    void draw_mesh(MeshHandle mesh, const core::Mat4& world, MaterialHandle mat) override {
        (void)mat;
        if (!initialized_ || mesh >= meshes_.size()) {
            return;
        }

        const GpuMesh& gpu_mesh = meshes_[mesh];
        const D3D12_VERTEX_BUFFER_VIEW vb_view = {
            gpu_mesh.vertex_buffer->GetGPUVirtualAddress(),
            gpu_mesh.vertex_buffer_size,
            gpu_mesh.vertex_stride,
        };
        const D3D12_INDEX_BUFFER_VIEW ib_view = {
            gpu_mesh.index_buffer->GetGPUVirtualAddress(),
            gpu_mesh.index_count * sizeof(uint16_t),
            DXGI_FORMAT_R16_UINT,
        };
        command_list_->IASetVertexBuffers(0, 1, &vb_view);
        command_list_->IASetIndexBuffer(&ib_view);

        core::Mat4 projection = projection_matrix_;
        if (has_scene_viewport_) {
            const float aspect =
                static_cast<float>(scene_viewport_.width) /
                static_cast<float>(scene_viewport_.height);
            projection = perspective_matrix(45.0f * 3.14159265f / 180.0f, aspect, 0.1f, 100.0f);
        }

        const core::Mat4 world_view = core::simd::multiply(world, view_matrix_);
        const core::Mat4 world_view_proj = core::simd::multiply(world_view, projection);

        TransformConstants constants{};
        copy_matrix(constants.world_view_proj, world_view_proj);

        void* mapped = nullptr;
        const D3D12_RANGE read_range{0, 0};
        if (FAILED(constant_buffer_->Map(frame_index_, &read_range, &mapped))) {
            return;
        }
        std::memcpy(mapped, &constants, sizeof(constants));
        constant_buffer_->Unmap(frame_index_, nullptr);

        command_list_->DrawIndexedInstanced(gpu_mesh.index_count, 1, 0, 0, 0);
    }

    void end_frame() override {
        if (!initialized_) {
            return;
        }

        ID3D12Resource* back_buffer = render_targets_[frame_index_].Get();
        transition_resource(command_list_.Get(), back_buffer, D3D12_RESOURCE_STATE_RENDER_TARGET,
                            D3D12_RESOURCE_STATE_PRESENT);

        if (FAILED(command_list_->Close())) {
            return;
        }

        ID3D12CommandList* lists[] = {command_list_.Get()};
        command_queue_->ExecuteCommandLists(1, lists);

        swap_chain_->Present(1, 0);
        has_presented_ = true;

        const UINT64 signal_value = fence_values_[frame_index_] + 1;
        command_queue_->Signal(fence_.Get(), signal_value);
        fence_values_[frame_index_] = signal_value;

        frame_index_ = swap_chain_->GetCurrentBackBufferIndex();
    }

    void resize(uint32_t w, uint32_t h) override {
        if (!initialized_ || w == 0 || h == 0) {
            return;
        }

        wait_for_gpu();

        for (uint32_t i = 0; i < k_frame_count; ++i) {
            render_targets_[i].Reset();
            fence_values_[i] = fence_->GetCompletedValue();
        }

        if (FAILED(swap_chain_->ResizeBuffers(k_frame_count, w, h, DXGI_FORMAT_UNKNOWN, 0))) {
            return;
        }

        frame_index_ = swap_chain_->GetCurrentBackBufferIndex();
        width_ = w;
        height_ = h;

        create_render_targets();
        create_depth_stencil();
        update_view_projection();
        update_viewport_scissor();
        has_presented_ = false;
    }

private:
    bool create_device() {
        if (FAILED(CreateDXGIFactory2(0, IID_PPV_ARGS(&dxgi_factory_)))) {
            return false;
        }

        ComPtr<IDXGIAdapter1> adapter;
        for (UINT adapter_index = 0;
             dxgi_factory_->EnumAdapters1(adapter_index, &adapter) != DXGI_ERROR_NOT_FOUND;
             ++adapter_index) {
            DXGI_ADAPTER_DESC1 desc{};
            adapter->GetDesc1(&desc);
            if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0) {
                continue;
            }
            if (SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0,
                                            IID_PPV_ARGS(&device_)))) {
                break;
            }
            adapter.Reset();
        }

        if (!device_) {
            ComPtr<IDXGIAdapter> warp_adapter;
            if (FAILED(dxgi_factory_->EnumWarpAdapter(IID_PPV_ARGS(&warp_adapter)))) {
                return false;
            }
            if (FAILED(D3D12CreateDevice(warp_adapter.Get(), D3D_FEATURE_LEVEL_11_0,
                                         IID_PPV_ARGS(&device_)))) {
                return false;
            }
        }

        return true;
    }

    bool create_command_objects() {
        D3D12_COMMAND_QUEUE_DESC queue_desc{};
        queue_desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        if (FAILED(device_->CreateCommandQueue(&queue_desc, IID_PPV_ARGS(&command_queue_)))) {
            return false;
        }

        for (uint32_t i = 0; i < k_frame_count; ++i) {
            if (FAILED(device_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                                                      IID_PPV_ARGS(&command_allocators_[i])))) {
                return false;
            }
        }

        if (FAILED(device_->CreateCommandList(
                0, D3D12_COMMAND_LIST_TYPE_DIRECT, command_allocators_[0].Get(), nullptr,
                IID_PPV_ARGS(&command_list_)))) {
            return false;
        }
        command_list_->Close();

        if (FAILED(device_->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence_)))) {
            return false;
        }

        fence_event_ = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        if (fence_event_ == nullptr) {
            return false;
        }

        return true;
    }

    bool create_swap_chain() {
        DXGI_SWAP_CHAIN_DESC1 swap_chain_desc{};
        swap_chain_desc.Width = width_;
        swap_chain_desc.Height = height_;
        swap_chain_desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        swap_chain_desc.SampleDesc.Count = 1;
        swap_chain_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        swap_chain_desc.BufferCount = k_frame_count;
        swap_chain_desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

        ComPtr<IDXGISwapChain1> swap_chain;
        if (FAILED(dxgi_factory_->CreateSwapChainForHwnd(
                command_queue_.Get(), hwnd_, &swap_chain_desc, nullptr, nullptr,
                &swap_chain))) {
            return false;
        }

        if (FAILED(swap_chain.As(&swap_chain_))) {
            return false;
        }

        dxgi_factory_->MakeWindowAssociation(hwnd_, DXGI_MWA_NO_ALT_ENTER);
        frame_index_ = swap_chain_->GetCurrentBackBufferIndex();
        return true;
    }

    bool create_render_targets() {
        D3D12_DESCRIPTOR_HEAP_DESC rtv_heap_desc{};
        rtv_heap_desc.NumDescriptors = k_frame_count;
        rtv_heap_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        rtv_heap_desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
        if (FAILED(device_->CreateDescriptorHeap(&rtv_heap_desc, IID_PPV_ARGS(&rtv_heap_)))) {
            return false;
        }

        rtv_descriptor_size_ = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        const D3D12_CPU_DESCRIPTOR_HANDLE rtv_start = rtv_heap_->GetCPUDescriptorHandleForHeapStart();

        for (uint32_t i = 0; i < k_frame_count; ++i) {
            if (FAILED(swap_chain_->GetBuffer(i, IID_PPV_ARGS(&render_targets_[i])))) {
                return false;
            }

            const D3D12_CPU_DESCRIPTOR_HANDLE rtv_handle = {
                rtv_start.ptr + static_cast<SIZE_T>(i) * rtv_descriptor_size_};
            device_->CreateRenderTargetView(render_targets_[i].Get(), nullptr, rtv_handle);
        }

        return true;
    }

    bool create_depth_stencil() {
        D3D12_DESCRIPTOR_HEAP_DESC dsv_heap_desc{};
        dsv_heap_desc.NumDescriptors = 1;
        dsv_heap_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
        if (FAILED(device_->CreateDescriptorHeap(&dsv_heap_desc, IID_PPV_ARGS(&dsv_heap_)))) {
            return false;
        }

        D3D12_RESOURCE_DESC depth_desc{};
        depth_desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        depth_desc.Width = width_;
        depth_desc.Height = height_;
        depth_desc.DepthOrArraySize = 1;
        depth_desc.MipLevels = 1;
        depth_desc.Format = DXGI_FORMAT_D32_FLOAT;
        depth_desc.SampleDesc.Count = 1;
        depth_desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

        D3D12_CLEAR_VALUE clear_value{};
        clear_value.Format = DXGI_FORMAT_D32_FLOAT;
        clear_value.DepthStencil.Depth = 1.0f;

        D3D12_HEAP_PROPERTIES heap_props{};
        heap_props.Type = D3D12_HEAP_TYPE_DEFAULT;

        if (FAILED(device_->CreateCommittedResource(
                &heap_props, D3D12_HEAP_FLAG_NONE, &depth_desc, D3D12_RESOURCE_STATE_DEPTH_WRITE,
                &clear_value, IID_PPV_ARGS(&depth_stencil_)))) {
            return false;
        }

        device_->CreateDepthStencilView(
            depth_stencil_.Get(), nullptr, dsv_heap_->GetCPUDescriptorHandleForHeapStart());
        return true;
    }

    bool create_root_signature_and_pso() {
        D3D12_ROOT_PARAMETER root_parameter{};
        root_parameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
        root_parameter.Descriptor.ShaderRegister = 0;
        root_parameter.ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

        D3D12_ROOT_SIGNATURE_DESC root_signature_desc{};
        root_signature_desc.NumParameters = 1;
        root_signature_desc.pParameters = &root_parameter;
        root_signature_desc.Flags =
            D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

        ComPtr<ID3DBlob> signature_blob;
        ComPtr<ID3DBlob> signature_error;
        if (FAILED(D3D12SerializeRootSignature(&root_signature_desc,
                                               D3D_ROOT_SIGNATURE_VERSION_1, &signature_blob,
                                               &signature_error))) {
            return false;
        }

        if (FAILED(device_->CreateRootSignature(0, signature_blob->GetBufferPointer(),
                                                signature_blob->GetBufferSize(),
                                                IID_PPV_ARGS(&root_signature_)))) {
            return false;
        }

        ComPtr<ID3DBlob> vs_blob;
        ComPtr<ID3DBlob> ps_blob;
        if (!compile_shader(k_vs_source, "main", "vs_5_0", vs_blob) ||
            !compile_shader(k_ps_source, "main", "ps_5_0", ps_blob)) {
            return false;
        }

        D3D12_INPUT_ELEMENT_DESC input_layout[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0,
             D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
            {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12,
             D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        };

        D3D12_GRAPHICS_PIPELINE_STATE_DESC pso_desc{};
        pso_desc.pRootSignature = root_signature_.Get();
        pso_desc.VS = {vs_blob->GetBufferPointer(), vs_blob->GetBufferSize()};
        pso_desc.PS = {ps_blob->GetBufferPointer(), ps_blob->GetBufferSize()};
        pso_desc.BlendState.RenderTarget[0].RenderTargetWriteMask =
            D3D12_COLOR_WRITE_ENABLE_ALL;
        pso_desc.SampleMask = UINT_MAX;
        pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        pso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_BACK;
        pso_desc.RasterizerState.FrontCounterClockwise = FALSE;
        pso_desc.DepthStencilState.DepthEnable = TRUE;
        pso_desc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
        pso_desc.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
        pso_desc.InputLayout = {input_layout, _countof(input_layout)};
        pso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        pso_desc.NumRenderTargets = 1;
        pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
        pso_desc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
        pso_desc.SampleDesc.Count = 1;

        return SUCCEEDED(device_->CreateGraphicsPipelineState(&pso_desc, IID_PPV_ARGS(&pipeline_state_)));
    }

    static size_t align_up(size_t value, size_t alignment) {
        return (value + alignment - 1) & ~(alignment - 1);
    }

    bool create_upload_buffer(size_t size, ComPtr<ID3D12Resource>& out_buffer) {
        D3D12_HEAP_PROPERTIES upload_heap{};
        upload_heap.Type = D3D12_HEAP_TYPE_UPLOAD;

        D3D12_RESOURCE_DESC buffer_desc{};
        buffer_desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        buffer_desc.Width = align_up(size, 256);
        buffer_desc.Height = 1;
        buffer_desc.DepthOrArraySize = 1;
        buffer_desc.MipLevels = 1;
        buffer_desc.Format = DXGI_FORMAT_UNKNOWN;
        buffer_desc.SampleDesc.Count = 1;
        buffer_desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

        return SUCCEEDED(device_->CreateCommittedResource(
            &upload_heap, D3D12_HEAP_FLAG_NONE, &buffer_desc, D3D12_RESOURCE_STATE_GENERIC_READ,
            nullptr, IID_PPV_ARGS(&out_buffer)));
    }

    bool create_default_mesh() {
        MeshUploadDesc desc{};
        std::vector<MeshUploadVertex> vertices;
        vertices.resize(_countof(k_cube_vertices));
        for (size_t i = 0; i < vertices.size(); ++i) {
            std::memcpy(vertices[i].position, k_cube_vertices[i].position, sizeof(float) * 3);
            std::memcpy(vertices[i].color, k_cube_vertices[i].color, sizeof(float) * 4);
        }
        desc.vertices = vertices.data();
        desc.vertex_count = static_cast<uint32_t>(vertices.size());
        desc.indices = k_cube_indices;
        desc.index_count = static_cast<uint32_t>(_countof(k_cube_indices));
        return register_mesh(desc) == 0;
    }

    bool create_constant_buffer() {
        const size_t buffer_size = 256 * k_frame_count;
        return create_upload_buffer(buffer_size, constant_buffer_);
    }

    bool create_srv_descriptor_heap() {
        D3D12_DESCRIPTOR_HEAP_DESC srv_heap_desc{};
        srv_heap_desc.NumDescriptors = k_srv_heap_size;
        srv_heap_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        srv_heap_desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        return SUCCEEDED(
            device_->CreateDescriptorHeap(&srv_heap_desc, IID_PPV_ARGS(&srv_heap_)));
    }

    void update_view_projection() {
        const float aspect = static_cast<float>(width_) / static_cast<float>(height_);
        projection_matrix_ = perspective_matrix(45.0f * 3.14159265f / 180.0f, aspect, 0.1f, 100.0f);
        view_matrix_ = look_at_matrix({0.0f, 0.0f, -3.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f});
    }

    void update_viewport_scissor() {
        viewport_ = {};
        viewport_.Width = static_cast<float>(width_);
        viewport_.Height = static_cast<float>(height_);
        viewport_.MaxDepth = 1.0f;

        scissor_ = {};
        scissor_.right = static_cast<LONG>(width_);
        scissor_.bottom = static_cast<LONG>(height_);
    }

    void wait_for_frame(uint32_t frame) {
        if (fence_->GetCompletedValue() < fence_values_[frame]) {
            if (FAILED(fence_->SetEventOnCompletion(fence_values_[frame], fence_event_))) {
                return;
            }
            WaitForSingleObject(fence_event_, INFINITE);
        }
    }

    void wait_for_gpu() {
        if (command_queue_ == nullptr || fence_ == nullptr) {
            return;
        }

        const UINT64 fence_value = fence_values_[frame_index_] + 1;
        command_queue_->Signal(fence_.Get(), fence_value);
        fence_->SetEventOnCompletion(fence_value, fence_event_);
        WaitForSingleObject(fence_event_, INFINITE);
        fence_values_[frame_index_] = fence_value;
    }

    HWND hwnd_ = nullptr;
    uint32_t width_ = 0;
    uint32_t height_ = 0;
    uint32_t frame_index_ = 0;
    uint32_t rtv_descriptor_size_ = 0;
    bool initialized_ = false;
    bool has_presented_ = false;
    bool has_scene_viewport_ = false;
    SceneViewport scene_viewport_{};

    core::Mat4 view_matrix_{};
    core::Mat4 projection_matrix_{};

    ComPtr<IDXGIFactory4> dxgi_factory_;
    ComPtr<ID3D12Device> device_;
    ComPtr<ID3D12CommandQueue> command_queue_;
    ComPtr<IDXGISwapChain3> swap_chain_;
    ComPtr<ID3D12DescriptorHeap> rtv_heap_;
    ComPtr<ID3D12DescriptorHeap> dsv_heap_;
    ComPtr<ID3D12DescriptorHeap> srv_heap_;
    ComPtr<ID3D12Resource> render_targets_[k_frame_count];
    ComPtr<ID3D12Resource> depth_stencil_;
    ComPtr<ID3D12CommandAllocator> command_allocators_[k_frame_count];
    ComPtr<ID3D12GraphicsCommandList> command_list_;
    ComPtr<ID3D12RootSignature> root_signature_;
    ComPtr<ID3D12PipelineState> pipeline_state_;
    ComPtr<ID3D12Resource> constant_buffer_;
    std::vector<GpuMesh> meshes_;
    ComPtr<ID3D12Fence> fence_;
    HANDLE fence_event_ = nullptr;
    UINT64 fence_values_[k_frame_count]{};

    D3D12_VIEWPORT viewport_{};
    D3D12_RECT scissor_{};
    D3D12_VIEWPORT scene_viewport_state_{};
    D3D12_RECT scene_scissor_state_{};
};

} // namespace

std::unique_ptr<IRenderDevice> create_device(Backend backend) {
    if (backend == Backend::DX12) {
        return std::make_unique<Dx12Device>();
    }
    return nullptr;
}

} // namespace bare::render

#else

namespace bare::render {

std::unique_ptr<IRenderDevice> create_device(Backend backend) {
    (void)backend;
    return nullptr;
}

} // namespace bare::render

#endif