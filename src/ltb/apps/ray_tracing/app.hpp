// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/exec/update_loop.hpp"
#include "ltb/rt/acceleration_structure.hpp"
#include "ltb/rt/ray_tracing_pipeline.hpp"
#include "ltb/vlk/image_view.hpp"
#include "ltb/vlk/objs/vulkan_buffer.hpp"
#include "ltb/vlk/objs/vulkan_command_and_sync.hpp"
#include "ltb/vlk/objs/vulkan_graphics_pipeline.hpp"
#include "ltb/vlk/objs/vulkan_image.hpp"
#include "ltb/vlk/objs/vulkan_presentation.hpp"
#include "ltb/window/window.hpp"

namespace ltb
{

/// \brief Traces rays into a scene of boxes on a reflective floor, and draws the result
///        to the window.
class RayTracingApp
{
public:
    /// \brief `window` has to stay where it is for as long as the app exists.
    static auto create( window::Window const& window ) -> utils::Result< RayTracingApp >;

    auto fixed_step_update( exec::UpdateLoopStatus const& status ) -> exec::UpdateRequests;
    auto frame_update( exec::UpdateLoopStatus const& status ) -> exec::UpdateRequests;

    auto on_resize( glm::ivec2 size ) -> utils::Result< void >;
    auto clean_up( ) -> utils::Result< void >;

private:
    /// \brief The push constants of `ray_tracing/scene.rgen`.
    struct Camera
    {
        glm::vec4 eye                = { };
        glm::vec4 forward            = { };
        glm::vec4 right              = { };
        glm::vec4 up                 = { };
        glm::vec4 direction_to_light = { };
    };

    /// \brief The image rays are traced into, which is as big as the window.
    struct Target
    {
        vlk::objs::VulkanImage image;
        vlk::ImageView         view;
    };

    RayTracingApp(
        vlk::objs::VulkanGpu              gpu,
        vk::Queue                         graphics_queue,
        vk::Queue                         present_queue,
        vlk::objs::VulkanPresentation     presentation,
        vlk::objs::VulkanCommandAndSync   cmd_and_sync,
        vlk::objs::VulkanBuffer           box_mesh,
        vlk::AccelerationStructure        box,
        vlk::AccelerationStructure        scene,
        vlk::RayTracingPipeline           ray_tracing,
        vk::UniqueSampler                 sampler,
        vlk::objs::VulkanGraphicsPipeline display,
        Target                            target
    );

    static auto create_target( vlk::objs::VulkanGpu const& gpu, vk::Extent2D extent )
        -> utils::Result< Target >;

    /// \brief Points the ray tracing pipeline (which writes it) and the display pipeline
    ///        (which reads it) at `target`.
    static auto use_target(
        vlk::objs::VulkanGpu const&              gpu,
        vlk::RayTracingPipeline const&           ray_tracing,
        vlk::objs::VulkanGraphicsPipeline const& display,
        vk::Sampler                              sampler,
        Target const&                            target
    ) -> void;

    auto rebuild_presentation( vlk::objs::Rebuild rebuild ) -> utils::Result< void >;
    auto render( ) -> utils::Result< void >;
    auto record_render_commands( vlk::objs::FrameInfo const& frame ) -> utils::Result< void >;

    // Declared in dependency order, so they are destroyed in reverse.
    vlk::objs::VulkanGpu            gpu_;
    vk::Queue                       graphics_queue_;
    vk::Queue                       present_queue_;
    vlk::objs::VulkanPresentation   presentation_;
    vlk::objs::VulkanCommandAndSync cmd_and_sync_;

    /// \brief The one mesh in the scene. The hit shader reads it, so it is kept.
    vlk::objs::VulkanBuffer    box_mesh_;
    vlk::AccelerationStructure box_;
    /// \brief The floor and the boxes on it, all instances of `box_`.
    vlk::AccelerationStructure scene_;
    vlk::RayTracingPipeline    ray_tracing_;

    vk::UniqueSampler                 sampler_;
    vlk::objs::VulkanGraphicsPipeline display_;
    Target                            target_;

    /// \brief Radians around the scene. Changed by the fixed step update.
    float32 camera_angle_ = 0.0F;
};

} // namespace ltb
