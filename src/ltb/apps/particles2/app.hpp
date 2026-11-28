// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/cam/camera_2d.hpp"
#include "ltb/exec/update_loop.hpp"
#include "ltb/gui/imgui_glfw_vulkan_setup.hpp"
#include "ltb/vlk/objs/vulkan_buffer.hpp"
#include "ltb/vlk/objs/vulkan_command_and_sync.hpp"
#include "ltb/vlk/objs/vulkan_compute_pipeline.hpp"
#include "ltb/vlk/objs/vulkan_gpu.hpp"
#include "ltb/vlk/objs/vulkan_graphics_pipeline.hpp"
#include "ltb/window/glfw_window.hpp"

// standard
#include <unordered_set>

namespace ltb
{

// https://vulkan-tutorial.com/Compute_Shader

// Good reference:
// https://github.com/SaschaWillems/Vulkan-Samples/tree/main/samples/api/compute_nbody

struct Particle
{
    glm::vec4 position = { };
    glm::vec4 velocity = { };
};

class Particles2App
{
public:
    /// \brief `window` has to stay where it is for as long as the app exists.
    static auto create( window::GlfwWindow const& window ) -> utils::Result< Particles2App >;

    auto fixed_step_update( exec::UpdateLoopStatus const& status ) -> exec::UpdateRequests;
    auto frame_update( exec::UpdateLoopStatus const& status ) -> exec::UpdateRequests;

    auto configure_gui( ) -> void;

    auto on_resize( glm::ivec2 size ) -> utils::Result< void >;
    auto clean_up( ) -> utils::Result< void >;

private:
    Particles2App(
        vlk::objs::VulkanGpu              gpu,
        vk::Queue                         graphics_and_compute_queue,
        vk::Queue                         present_queue,
        vlk::objs::VulkanPresentation     presentation,
        gui::ImguiGlfwVulkanSetup         imgui,
        vlk::objs::VulkanComputePipeline  compute,
        vlk::objs::VulkanCommandAndSync   compute_cmd_and_sync,
        vlk::objs::VulkanBuffer           gpu_particles,
        vlk::objs::VulkanBuffer           compute_ubo,
        vlk::objs::VulkanGraphicsPipeline graphics,
        vlk::objs::VulkanCommandAndSync   graphics_cmd_and_sync,
        vlk::objs::VulkanBuffer           camera_ubo
    );

    // The steps of `create()`, in the order they run.
    static auto create_presentation( vlk::objs::VulkanGpu const& gpu )
        -> utils::Result< vlk::objs::VulkanPresentation >;

    static auto create_compute_pipeline( vlk::objs::VulkanGpu const& gpu )
        -> utils::Result< vlk::objs::VulkanComputePipeline >;

    /// \brief Creates a mapped uniform buffer with one range of `size` bytes per frame in
    ///        flight, and points `binding` of each frame's descriptor set at its range.
    static auto create_uniform_buffer(
        vlk::objs::VulkanGpu const&             gpu,
        vk::DeviceSize                          size,
        std::vector< vk::DescriptorSet > const& descriptor_sets,
        uint32                                  binding
    ) -> utils::Result< vlk::objs::VulkanBuffer >;

    /// \brief Creates the particle buffer (one range per frame in flight) and uploads the
    ///        initial particles to every range.
    static auto create_particles(
        vlk::objs::VulkanGpu const& gpu,
        vlk::CommandPool const&     command_pool,
        vk::Queue const&            queue
    ) -> utils::Result< vlk::objs::VulkanBuffer >;

    /// \brief Points each frame's compute descriptors at the previous and current ranges.
    static auto bind_particles(
        vlk::objs::VulkanGpu const&             gpu,
        vlk::objs::VulkanComputePipeline const& compute,
        vlk::objs::VulkanBuffer const&          gpu_particles
    ) -> utils::Result< void >;

    static auto create_display_pipeline(
        vlk::objs::VulkanGpu const&          gpu,
        vlk::objs::VulkanPresentation const& presentation
    ) -> utils::Result< vlk::objs::VulkanGraphicsPipeline >;

    /// \brief Records every frame's compute commands once, instead of on each frame.
    auto record_all_compute_commands( ) -> utils::Result< void >;

    /// \brief The compute pass that hasn't been waited for yet, if any, as something for the
    ///        next submission to wait for at `stage`. Each pass can only be waited for once.
    auto take_compute_semaphore( vk::PipelineStageFlags stage )
        -> std::vector< vlk::objs::SemaphoreAndStage >;

    auto compute( ) -> utils::Result< void >;
    auto update_compute_uniforms( vlk::objs::FrameInfo const& frame ) -> utils::Result< void >;
    auto record_compute_commands( vlk::objs::FrameInfo const& frame ) -> utils::Result< void >;

    auto rebuild_presentation( vlk::objs::Rebuild rebuild ) -> utils::Result< void >;
    auto render( ) -> utils::Result< void >;
    auto update_camera_uniforms( vlk::objs::FrameInfo const& frame ) -> utils::Result< void >;
    auto record_render_commands( vlk::objs::FrameInfo const& frame ) -> utils::Result< void >;

    // Declared in dependency order, so they are destroyed in reverse.
    vlk::objs::VulkanGpu gpu_;
    vk::Queue            graphics_and_compute_queue_;
    vk::Queue            present_queue_;

    vlk::objs::VulkanPresentation presentation_;
    gui::ImguiGlfwVulkanSetup     imgui_;

    vlk::objs::VulkanComputePipeline compute_;
    vlk::objs::VulkanCommandAndSync  compute_cmd_and_sync_;
    vlk::objs::VulkanBuffer          gpu_particles_;

    utils::Duration              delta_time_ = utils::Duration::zero( );
    vlk::objs::VulkanBuffer      compute_ubo_;
    std::unordered_set< uint32 > compute_frames_updated_ = { };

    std::optional< vk::Semaphore > compute_semaphore_ = std::nullopt;

    vlk::objs::VulkanGraphicsPipeline graphics_;
    vlk::objs::VulkanCommandAndSync   graphics_cmd_and_sync_;

    vlk::objs::VulkanBuffer      camera_ubo_;
    cam::Camera2d                camera_                = { };
    std::unordered_set< uint32 > camera_frames_updated_ = { };
};

} // namespace ltb
