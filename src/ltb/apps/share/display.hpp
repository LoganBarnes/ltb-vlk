// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "common.hpp"
#include "ltb/exec/app_defaults.hpp"
#include "ltb/exec/update_loop.hpp"
#include "ltb/ipc/channel.hpp"
#include "ltb/vlk/image_view.hpp"
#include "ltb/vlk/objs/vulkan_command_and_sync.hpp"
#include "ltb/vlk/objs/vulkan_gpu.hpp"
#include "ltb/vlk/objs/vulkan_graphics_pipeline.hpp"
#include "ltb/vlk/objs/vulkan_image.hpp"
#include "ltb/vlk/objs/vulkan_presentation.hpp"
#include "ltb/vlk/shared_image.hpp"
#include "ltb/window/glfw_window.hpp"

// standard
#include <array>
#include <list>
#include <optional>
#include <vector>

namespace ltb::share
{

struct DisplaySettings
{
    /// \brief Where to listen for producers.
    ipc::ChannelAddress address = { };
};

/// \brief Opens a window and shows the latest frame from every connected producer, each in
///        its own tile.
class ShareDisplay
{
public:
    /// \brief `window` has to stay where it is for as long as the display exists.
    static auto create( window::Window const& window, DisplaySettings const& settings )
        -> utils::Result< ShareDisplay >;

    auto fixed_step_update( exec::UpdateLoopStatus const& status ) -> exec::UpdateRequests;
    auto frame_update( exec::UpdateLoopStatus const& status ) -> exec::UpdateRequests;
    auto on_resize( glm::ivec2 size ) -> utils::Result< void >;
    auto clean_up( ) -> utils::Result< void >;

private:
    struct Producer
    {

        uint64       id;
        ipc::Channel channel;

        /// \brief Set once the producer has introduced itself and its memory was imported.
        std::optional< HelloMessage > hello = std::nullopt;

        /// \brief The producer's images, backed by memory imported from the producer.
        std::vector< vlk::SharedImage > slots = { };

        /// \brief The display's own copy of the latest frame, which it samples when drawing.
        ///        Copying lets the producer keep rendering while the display draws.
        ///        Created along with `slots`, once the producer has said hello.
        std::optional< vlk::objs::VulkanImage > texture        = std::nullopt;
        std::optional< vlk::ImageView >         texture_view   = std::nullopt;
        vk::ImageLayout                         texture_layout = vk::ImageLayout::eUndefined;

        /// \brief Which descriptor set (and so which texture binding) this producer uses.
        std::optional< uint32 > tile = std::nullopt;

        /// \brief The newest finished frame that hasn't been copied yet.
        std::optional< uint32 > ready_slot = std::nullopt;

        bool has_frame    = false;
        bool disconnected = false;
    };

    /// \brief A slot to hand back to its producer once the GPU is done copying from it.
    struct PendingRelease
    {
        uint64 producer_id = 0U;
        uint32 slot        = 0U;
    };

    ShareDisplay(
        vlk::objs::VulkanGpu              gpu,
        vlk::objs::VulkanPresentation     presentation,
        vlk::objs::VulkanGraphicsPipeline pipeline,
        vlk::objs::VulkanCommandAndSync   cmd_and_sync,
        vk::UniqueSampler                 sampler,
        ipc::ChannelListener              listener
    );

    /// \brief The pipeline that draws one textured tile per producer.
    static auto create_tile_pipeline(
        vlk::objs::VulkanGpu const&          gpu,
        vlk::objs::VulkanPresentation const& presentation
    ) -> utils::Result< vlk::objs::VulkanGraphicsPipeline >;

    // Declared in dependency order, so they are destroyed in reverse.
    vlk::objs::VulkanGpu gpu_;
    vk::Queue            graphics_queue_;
    vk::Queue            present_queue_;
    uint32               graphics_family_;

    vlk::objs::VulkanPresentation     presentation_;
    vlk::objs::VulkanGraphicsPipeline pipeline_;
    vlk::objs::VulkanCommandAndSync   cmd_and_sync_;
    vk::UniqueSampler                 sampler_;

    ipc::ChannelListener listener_;

    std::list< Producer >                        producers_   = { };
    std::array< bool, max_producers >            tile_in_use_ = { };
    std::vector< std::vector< PendingRelease > > releases_by_frame_
        = std::vector< std::vector< PendingRelease > >( exec::max_frames_in_flight );
    uint64 next_producer_id_ = 0U;

    /// \brief The error that stopped the display, returned from clean_up() so the process
    ///        exits with a failure code.
    std::optional< utils::Error > failure_ = std::nullopt;

    auto accept_connections( ) -> utils::Result< void >;
    auto receive_messages( Producer& producer ) -> utils::Result< void >;
    auto import_producer(
        Producer&                         producer,
        HelloMessage const&               hello,
        std::vector< ipc::NativeHandle >& handles
    ) -> utils::Result< void >;
    auto remove_disconnected_producers( ) -> utils::Result< void >;
    auto send_release( Producer const& producer, uint32 slot ) -> void;
    auto send_releases( uint32 frame_index ) -> void;

    auto render( ) -> utils::Result< void >;
    auto record_frame( vlk::objs::FrameInfo const& frame ) -> utils::Result< void >;
    auto record_copies( vlk::objs::FrameInfo const& frame ) -> void;
    auto record_tiles( vlk::objs::FrameInfo const& frame ) -> void;
    auto rebuild_presentation( vlk::objs::Rebuild rebuild ) -> utils::Result< void >;
};

} // namespace ltb::share
