// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/exec/update_loop.hpp"
#include "ltb/ipc/channel.hpp"
#include "ltb/vlk/command_buffer.hpp"
#include "ltb/vlk/command_pool.hpp"
#include "ltb/vlk/fence.hpp"
#include "ltb/vlk/framebuffer.hpp"
#include "ltb/vlk/image_view.hpp"
#include "ltb/vlk/objs/vulkan_gpu.hpp"
#include "ltb/vlk/objs/vulkan_graphics_pipeline.hpp"
#include "ltb/vlk/render_pass.hpp"
#include "ltb/vlk/shared_image.hpp"

// standard
#include <chrono>
#include <optional>

namespace ltb::share
{

struct ProducerSettings
{
    /// \brief Where the display is listening.
    ipc::ChannelAddress display_address = { };

    /// \brief The size of the rendered images.
    vk::Extent2D extent = { 512U, 512U };

    /// \brief 0 to 1. Picks the colors of the pattern so producers are easy to tell apart.
    float32 hue = 0.0F;

    float64 frames_per_second = 60.0;
};

/// \brief Renders an animated pattern offscreen (no window) into images whose memory is
///        shared with a display process.
class ShareProducer
{
public:
    /// \brief Sets up rendering and connects to the display. Fails if no display is listening.
    static auto create( ProducerSettings settings ) -> utils::Result< ShareProducer >;

    auto fixed_step_update( exec::UpdateLoopStatus const& status ) -> exec::UpdateRequests;
    auto frame_update( exec::UpdateLoopStatus const& status ) -> exec::UpdateRequests;
    auto on_resize( glm::ivec2 size ) -> utils::Result< void >;
    auto clean_up( ) -> utils::Result< void >;

private:
    using Clock = std::chrono::steady_clock;

    /// \brief One image the producer renders into and the display reads from.
    struct ImageSlot
    {

        vlk::SharedImage shared;
        vlk::ImageView   view;
        vlk::Framebuffer framebuffer;

        /// \brief True from when the frame is sent until the display releases it.
        bool shared_with_display = false;
    };

    ShareProducer(
        ProducerSettings                  settings,
        vlk::objs::VulkanGpu              gpu,
        vlk::RenderPass                   render_pass,
        vlk::objs::VulkanGraphicsPipeline pipeline,
        std::vector< ImageSlot >          slots,
        vlk::CommandPool                  command_pool,
        vlk::CommandBuffer                command_buffer,
        vlk::Fence                        render_fence,
        ipc::Channel                      display
    );

    // The steps of `create()`, in the order they run.
    static auto create_render_pass( vlk::objs::VulkanGpu const& gpu )
        -> utils::Result< vlk::RenderPass >;

    static auto
    create_pipeline( vlk::objs::VulkanGpu const& gpu, vlk::RenderPass const& render_pass )
        -> utils::Result< vlk::objs::VulkanGraphicsPipeline >;

    static auto create_slots(
        vlk::objs::VulkanGpu const& gpu,
        vlk::RenderPass const&      render_pass,
        vk::Extent2D                extent
    ) -> utils::Result< std::vector< ImageSlot > >;

    /// \brief Connects to the display and sends it a handle to each slot's memory.
    static auto connect_to_display(
        ProducerSettings const&         settings,
        vlk::objs::VulkanGpu const&     gpu,
        std::vector< ImageSlot > const& slots
    ) -> utils::Result< ipc::Channel >;

    ProducerSettings settings_;

    // Declared in dependency order, so they are destroyed in reverse.
    vlk::objs::VulkanGpu gpu_;
    vk::Queue            graphics_queue_;
    uint32               queue_family_;

    vlk::RenderPass                   render_pass_;
    vlk::objs::VulkanGraphicsPipeline pipeline_;

    std::vector< ImageSlot > slots_;

    vlk::CommandPool   command_pool_;
    vlk::CommandBuffer command_buffer_;
    vlk::Fence         render_fence_;

    ipc::Channel display_;

    Clock::time_point start_time_      = Clock::now( );
    Clock::time_point next_frame_time_ = start_time_;
    uint64            frame_number_    = 0U;

    /// \brief The error that stopped the producer, returned from clean_up() so the process
    ///        exits with a failure code.
    std::optional< utils::Error > failure_ = std::nullopt;

    /// \brief Handles messages from the display. Returns false once the display has gone.
    auto receive_messages( ) -> utils::Result< bool >;

    /// \brief One iteration: handle messages, then render a frame if a slot is free.
    ///        Returns false when the producer should stop.
    auto step( ) -> utils::Result< bool >;

    /// \brief Renders into a slot and tells the display. Returns false if the display has
    ///        closed the connection.
    auto render( uint32 slot_index ) -> utils::Result< bool >;
};

} // namespace ltb::share
