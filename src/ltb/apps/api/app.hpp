// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/exec/update_loop.hpp"
#include "ltb/utils/timers.hpp"
#include "ltb/vlk/buffer.hpp"
#include "ltb/vlk/command_buffer.hpp"
#include "ltb/vlk/command_pool.hpp"
#include "ltb/vlk/descriptor_pool.hpp"
#include "ltb/vlk/descriptor_set_layout.hpp"
#include "ltb/vlk/descriptor_sets.hpp"
#include "ltb/vlk/device.hpp"
#include "ltb/vlk/device_memory.hpp"
#include "ltb/vlk/fence.hpp"
#include "ltb/vlk/framebuffer.hpp"
#include "ltb/vlk/graphics_pipeline.hpp"
#include "ltb/vlk/image.hpp"
#include "ltb/vlk/image_view.hpp"
#include "ltb/vlk/instance.hpp"
#include "ltb/vlk/physical_device.hpp"
#include "ltb/vlk/pipeline_layout.hpp"
#include "ltb/vlk/render_pass.hpp"
#include "ltb/vlk/semaphore.hpp"
#include "ltb/vlk/shader_module.hpp"
#include "ltb/vlk/surface.hpp"
#include "ltb/vlk/swapchain.hpp"
#include "ltb/window/window.hpp"

namespace ltb
{

class ApiApp

{
public:
    /// \brief `window` has to stay where it is for as long as the app exists.
    static auto create( window::Window const& window ) -> utils::Result< ApiApp >;

    auto fixed_step_update( exec::UpdateLoopStatus const& status ) -> exec::UpdateRequests;
    auto frame_update( exec::UpdateLoopStatus const& status ) -> exec::UpdateRequests;

    auto on_resize( glm::ivec2 size ) -> utils::Result< void >;
    auto clean_up( ) -> utils::Result< void >;

private:
    // Each struct's members are declared in dependency order, so they are destroyed in
    // reverse. The same goes for the app's members below.

    struct VulkanSurfaceGpu
    {
        vlk::Instance instance;
        vlk::Surface  surface;
        vlk::Device   device;

        vk::Queue graphics_queue;
        vk::Queue present_queue;

        vlk::DescriptorPool descriptor_pool;
    };

    /// \brief The swapchain and everything that has to be recreated with it.
    struct Presentation
    {
        vlk::Swapchain                swapchain;
        std::vector< vlk::ImageView > swapchain_image_views;

        vlk::Image        depth_image;
        vlk::DeviceMemory depth_image_memory;
        vlk::ImageView    depth_image_view;

        std::vector< vlk::Framebuffer > framebuffers;
    };

    struct GraphicsPipeline
    {
        std::vector< vlk::ShaderModule > shader_modules;

        vlk::DescriptorSetLayout descriptor_set_layout;
        vlk::DescriptorSets      descriptor_sets;

        vlk::PipelineLayout   pipeline_layout;
        vlk::GraphicsPipeline pipeline;
    };

    struct CommandAndSynchronization
    {
        vlk::CommandPool command_pool;

        std::vector< vlk::CommandBuffer > command_buffers;
        std::vector< vlk::Fence >         in_flight_fences;
        std::vector< vlk::Semaphore >     image_available_semaphores;

        std::vector< vlk::Semaphore > render_finished_semaphores;

        uint32 current_frame_index = 0U;
    };

    struct CameraUniformBuffer
    {
        vlk::MemoryLayout layout;
        vlk::Buffer       buffer;
        vlk::DeviceMemory memory;
        uint8*            mapped_data;
    };

    struct VertexBufferObject
    {
        vlk::MemoryRange  position_range;
        vlk::MemoryRange  color_range;
        vlk::MemoryRange  index_range;
        vlk::Buffer       buffer;
        vlk::DeviceMemory memory;
    };

    struct FrameInfo
    {
        vk::CommandBuffer command_buffer;
        uint32            image_index;
        uint32            frame_index;
    };

    ApiApp(
        VulkanSurfaceGpu          gpu,
        vlk::RenderPass           render_pass,
        Presentation              present,
        GraphicsPipeline          graphics,
        CommandAndSynchronization cmd_and_sync,
        CameraUniformBuffer       camera_uniform,
        VertexBufferObject        vbo
    );

    // The steps of `create()`, in the order they run.
    static auto create_gpu( window::Window const& window ) -> utils::Result< VulkanSurfaceGpu >;

    /// \brief Pass the current swapchain as `old` when recreating it.
    static auto create_swapchain( VulkanSurfaceGpu const& gpu, vlk::Swapchain const* old )
        -> utils::Result< vlk::Swapchain >;

    /// \brief Builds the image views, depth buffer and framebuffers for `swapchain`.
    static auto create_presentation(
        VulkanSurfaceGpu const& gpu,
        vlk::Swapchain          swapchain,
        vlk::RenderPass const&  render_pass
    ) -> utils::Result< Presentation >;

    static auto create_graphics( VulkanSurfaceGpu const& gpu, vlk::RenderPass const& render_pass )
        -> utils::Result< GraphicsPipeline >;

    static auto create_command_and_sync( VulkanSurfaceGpu const& gpu, uint32 image_count )
        -> utils::Result< CommandAndSynchronization >;

    /// \brief Creates the camera buffer and points each frame's descriptor set at its range.
    static auto
    create_camera_buffers( VulkanSurfaceGpu const& gpu, GraphicsPipeline const& graphics )
        -> utils::Result< CameraUniformBuffer >;

    static auto
    create_vertex_buffer( VulkanSurfaceGpu const& gpu, vlk::CommandPool const& command_pool )
        -> utils::Result< VertexBufferObject >;

    /// \brief Writes the camera for the current swapchain size to every frame's range.
    auto set_camera_buffers( ) -> utils::Result< void >;

    /// \brief Waits for the GPU, then recreates the swapchain and everything built on it.
    auto rebuild_swapchain( ) -> utils::Result< void >;

    auto render( ) -> utils::Result< void >;
    auto record_render_commands( FrameInfo const& frame ) -> utils::Result< void >;

    VulkanSurfaceGpu gpu_;

    // Kept when the swapchain is rebuilt. The framebuffers in `present_` use it.
    vlk::RenderPass render_pass_;
    Presentation    present_;

    GraphicsPipeline          graphics_;
    CommandAndSynchronization cmd_and_sync_;
    CameraUniformBuffer       camera_uniform_;
    VertexBufferObject        vbo_;

    utils::Timer timer_ = { };
};

} // namespace ltb
