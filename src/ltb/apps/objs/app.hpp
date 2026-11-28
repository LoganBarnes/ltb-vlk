// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "app_pipeline.hpp"
#include "ltb/exec/update_loop.hpp"
#include "ltb/vlk/objs/vulkan_buffer.hpp"
#include "ltb/vlk/objs/vulkan_command_and_sync.hpp"
#include "ltb/vlk/objs/vulkan_presentation.hpp"
#include "ltb/window/window.hpp"

namespace ltb
{

class ObjsApp

{
public:
    /// \brief `window` has to stay where it is for as long as the app exists.
    static auto create( window::Window const& window ) -> utils::Result< ObjsApp >;

    auto fixed_step_update( exec::UpdateLoopStatus const& status ) -> exec::UpdateRequests;
    auto frame_update( exec::UpdateLoopStatus const& status ) -> exec::UpdateRequests;

    auto on_resize( glm::ivec2 size ) -> utils::Result< void >;
    auto clean_up( ) -> utils::Result< void >;

private:
    ObjsApp(
        vlk::objs::VulkanGpu                gpu,
        vk::Queue                           graphics_queue,
        vk::Queue                           present_queue,
        vlk::objs::VulkanPresentation       presentation,
        vlk::objs::VulkanBuffer             camera_ubo,
        ObjsAppPipeline                     graphics,
        vlk::objs::VulkanCommandAndSync     cmd_and_sync,
        ObjsAppPipeline::MeshPushConstants* top_model_uniforms,
        ObjsAppPipeline::MeshPushConstants* bottom_model_uniforms
    );

    auto rebuild_presentation( vlk::objs::Rebuild rebuild ) -> utils::Result< void >;
    auto render( ) -> utils::Result< void >;
    auto record_render_commands( vlk::objs::FrameInfo const& frame ) -> utils::Result< void >;

    // Declared in dependency order, so they are destroyed in reverse.
    vlk::objs::VulkanGpu          gpu_;
    vk::Queue                     graphics_queue_;
    vk::Queue                     present_queue_;
    vlk::objs::VulkanPresentation presentation_;

    vlk::objs::VulkanBuffer         camera_ubo_;
    ObjsAppPipeline                 graphics_;
    vlk::objs::VulkanCommandAndSync cmd_and_sync_;

    // Owned by `graphics_`.
    ObjsAppPipeline::MeshPushConstants* top_model_uniforms_;
    ObjsAppPipeline::MeshPushConstants* bottom_model_uniforms_;
};

} // namespace ltb
