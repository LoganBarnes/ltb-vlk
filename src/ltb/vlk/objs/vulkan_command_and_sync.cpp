// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/objs/vulkan_command_and_sync.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device.hpp"
#include "ltb/vlk/swapchain.hpp"

// external
#include <spdlog/spdlog.h>

// standard
#include <ranges>

namespace ltb::vlk::objs
{
namespace
{

struct GetSemaphore
{
    auto operator( )( SemaphoreAndStage const& sem_and_stage ) const -> vk::Semaphore
    {
        return sem_and_stage.semaphore;
    }
};

struct GetStage
{
    auto operator( )( SemaphoreAndStage const& sem_and_stage ) const -> vk::PipelineStageFlags
    {
        return sem_and_stage.stage;
    }
};

} // namespace

VulkanCommandAndSync::VulkanCommandAndSync(
    vk::Device const             device,
    CommandPool                  command_pool,
    std::vector< CommandBuffer > command_buffers,
    std::vector< Fence >         frame_fences,
    std::vector< Semaphore >     frame_semaphores,
    std::vector< Semaphore >     image_semaphores
)
    : device_( device )
    , command_pool_( std::move( command_pool ) )
    , command_buffers_( std::move( command_buffers ) )
    , frame_fences_( std::move( frame_fences ) )
    , frame_semaphores_( std::move( frame_semaphores ) )
    , image_semaphores_( std::move( image_semaphores ) )
{
}

auto VulkanCommandAndSync::create(
    VulkanGpu const&                   gpu,
    VulkanCommandAndSyncSettings const settings
) -> utils::Result< VulkanCommandAndSync >
{
    LTB_CHECK_VALID(
        settings.frame_count > 0U,
        "VulkanCommandAndSyncSettings::frame_count is the number of frames in flight and "
        "has to be at least 1"
    );

    auto const& device = gpu.device( );

    LTB_CHECK( auto command_pool, CommandPool::create( device, settings.command_pool ) );

    auto command_buffers  = std::vector< CommandBuffer >{ };
    auto frame_fences     = std::vector< Fence >{ };
    auto frame_semaphores = std::vector< Semaphore >{ };

    for ( auto frame_index = 0U; frame_index < settings.frame_count; ++frame_index )
    {
        LTB_CHECK( auto command_buffer, CommandBuffer::create( device, command_pool ) );
        LTB_CHECK( auto frame_fence, Fence::create( device ) );
        LTB_CHECK( auto frame_semaphore, Semaphore::create( device ) );

        command_buffers.push_back( std::move( command_buffer ) );
        frame_fences.push_back( std::move( frame_fence ) );
        frame_semaphores.push_back( std::move( frame_semaphore ) );
    }

    auto image_semaphores = std::vector< Semaphore >{ };
    for ( auto image_index = 0U; image_index < settings.image_count; ++image_index )
    {
        LTB_CHECK( auto image_semaphore, Semaphore::create( device ) );
        image_semaphores.push_back( std::move( image_semaphore ) );
    }

    return VulkanCommandAndSync{
        device.get( ),
        std::move( command_pool ),
        std::move( command_buffers ),
        std::move( frame_fences ),
        std::move( frame_semaphores ),
        std::move( image_semaphores ),
    };
}

auto VulkanCommandAndSync::start_frame(
    Swapchain const&    swapchain,
    FrameCommands const commands,
    vk::Queue const     submit_queue
) -> utils::Result< std::optional< FrameInfo > >
{
    // A frame was abandoned on this swapchain. It has to be rebuilt first.
    if ( abandoned_swapchain_ == swapchain.get( ) )
    {
        return std::nullopt;
    }
    abandoned_swapchain_ = nullptr;

    // Cleaning up after an abandoned frame failed. Acquiring an image with a semaphore
    // that is still signaled isn't allowed, so this has to work first.
    LTB_CHECK( this->wait_for_unwaited_semaphores( submit_queue ) );

    LTB_CHECK( auto frame, this->start_frame( commands ) );

    constexpr auto max_possible_timeout      = std::numeric_limits< uint64 >::max( );
    auto const     image_available_semaphore = this->get_frame_objects( ).frame_semaphore;

    auto const image_index_result = device_.acquireNextImageKHR(
        swapchain.get( ),
        max_possible_timeout,
        image_available_semaphore
    );

    if ( image_index_result.result == vk::Result::eErrorOutOfDateKHR )
    {
        // Swapchain needs to be recreated. Not a real error.
        return std::nullopt;
    }
    if ( image_index_result.result != vk::Result::eSuboptimalKHR
         && image_index_result.result != vk::Result::eSuccess )
    {
        return LTB_MAKE_UNEXPECTED_VULKAN_ERROR(
            image_index_result.result,
            "acquireNextImageKHR failed: {}",
            vk::to_string( image_index_result.result )
        );
    }
    // Suboptimal is a success code: the image is acquired and the semaphore will be
    // signaled, so keep rendering. Presenting reports that a rebuild is needed.
    frame.image_semaphore = image_available_semaphore;
    frame.image_index     = image_index_result.value;

    return frame;
}

auto VulkanCommandAndSync::start_frame( FrameCommands const commands ) -> utils::Result< FrameInfo >
{
    constexpr auto max_possible_timeout = std::numeric_limits< uint64 >::max( );

    auto const  frame_objects   = this->get_frame_objects( );
    auto const& command_buffer  = frame_objects.command_buffer;
    auto const& in_flight_fence = frame_objects.frame_fence;

    // After a failed submission nothing will signal the fence, and there is nothing to wait
    // for: the slot's earlier work was waited for before that frame was recorded.
    if ( !fence_reset_without_submit_ )
    {
        auto const     fences       = std::array{ in_flight_fence };
        constexpr auto wait_for_all = true;
        VK_CHECK( device_.waitForFences( fences, wait_for_all, max_possible_timeout ) );
    }

    if ( FrameCommands::RecordEachFrame == commands )
    {
        constexpr auto reset_flags = vk::CommandBufferResetFlags{ };
        VK_CHECK( command_buffer.reset( reset_flags ) );
    }

    return FrameInfo{
        .command_buffer  = command_buffer,
        .frame_fence     = in_flight_fence,
        .frame_index     = frame_index_,
        .image_semaphore = nullptr,
        .image_index     = std::numeric_limits< uint32 >::max( ),
    };
}

auto VulkanCommandAndSync::begin_commands( FrameInfo const& frame, FrameCommands const commands )
    -> utils::Result< void >
{
    if ( FrameCommands::RecordEachFrame == commands )
    {
        VK_CHECK( frame.command_buffer.begin( vk::CommandBufferBeginInfo{ } ) );
    }
    return utils::success( );
}

auto VulkanCommandAndSync::end_commands( FrameInfo const& frame, FrameCommands const commands )
    -> utils::Result< void >
{
    if ( FrameCommands::RecordEachFrame == commands )
    {
        VK_CHECK( frame.command_buffer.end( ) );
    }
    return utils::success( );
}

auto VulkanCommandAndSync::get_frame_objects( ) -> FrameObjects
{
    assert( frame_index_ < command_buffers_.size( ) );
    assert( frame_index_ < frame_fences_.size( ) );
    assert( frame_index_ < frame_semaphores_.size( ) );

    return {
        .command_buffer  = command_buffers_.at( frame_index_ ).get( ),
        .frame_fence     = frame_fences_.at( frame_index_ ).get( ),
        .frame_semaphore = frame_semaphores_.at( frame_index_ ).get( ),
    };
}

auto VulkanCommandAndSync::get_frame_objects( uint32 const frame_index )
    -> utils::Result< FrameObjects >
{
    LTB_CHECK_VALID( frame_index < command_buffers_.size( ) );
    LTB_CHECK_VALID( frame_index < frame_fences_.size( ) );
    LTB_CHECK_VALID( frame_index < frame_semaphores_.size( ) );

    return FrameObjects{
        .command_buffer  = command_buffers_[ frame_index ].get( ),
        .frame_fence     = frame_fences_[ frame_index ].get( ),
        .frame_semaphore = frame_semaphores_[ frame_index ].get( ),
    };
}

auto VulkanCommandAndSync::get_present_semaphore( FrameInfo const& frame )
    -> utils::Result< vk::Semaphore >
{
    // The swapchain may have been rebuilt with more images than originally expected.
    LTB_CHECK_VALID( std::numeric_limits< uint32 >::max( ) != frame.image_index );
    while ( image_semaphores_.size( ) <= frame.image_index )
    {
        LTB_CHECK( auto image_semaphore, Semaphore::create( device_ ) );
        image_semaphores_.push_back( std::move( image_semaphore ) );
    }
    LTB_CHECK_VALID( frame.image_index < image_semaphores_.size( ) );

    return image_semaphores_[ frame.image_index ].get( );
}

auto VulkanCommandAndSync::abandon_frame(
    FrameInfo const&        frame,
    Swapchain const&        swapchain,
    vk::Queue const&        submit_queue,
    UnwaitedSemaphore const unwaited
) -> void
{
    // The acquired image is never presented. Rebuilding the swapchain disposes of it.
    abandoned_swapchain_ = swapchain.get( );

    switch ( unwaited )
    {
        case UnwaitedSemaphore::ImageAvailable:
            unwaited_semaphores_.push_back( frame.image_semaphore );
            break;
        case UnwaitedSemaphore::RenderFinished:
            // `submit_for_present` found it already, so this only fails if that changed.
            if ( auto const render_finished = this->get_present_semaphore( frame ) )
            {
                unwaited_semaphores_.push_back( render_finished.value( ) );
            }
            else
            {
                spdlog::error(
                    "Could not find the semaphore of an abandoned frame: {}",
                    render_finished.error( ).error_message( )
                );
            }
            break;
    }

    if ( auto const waited = this->wait_for_unwaited_semaphores( submit_queue ); !waited )
    {
        spdlog::error(
            "{}. The next frame will try again before it acquires an image.",
            waited.error( ).error_message( )
        );
    }
}

auto VulkanCommandAndSync::wait_for_unwaited_semaphores( vk::Queue const& submit_queue )
    -> utils::Result< void >
{
    if ( unwaited_semaphores_.empty( ) )
    {
        return utils::success( );
    }

    auto const wait_stages = std::vector< vk::PipelineStageFlags >(
        unwaited_semaphores_.size( ),
        vk::PipelineStageFlagBits::eAllCommands
    );
    auto const submit_info = vk::SubmitInfo{ }
                                 .setWaitSemaphores( unwaited_semaphores_ )
                                 .setWaitDstStageMask( wait_stages );

    if ( auto const result = submit_queue.submit( submit_info, nullptr );
         vk::Result::eSuccess != result )
    {
        return LTB_MAKE_UNEXPECTED_VULKAN_ERROR(
            result,
            "Could not reset the semaphores of an abandoned frame (submitting a batch that "
            "waits for them failed: {})",
            vk::to_string( result )
        );
    }
    unwaited_semaphores_.clear( );

    // The semaphores can't be signaled or waited for again until that batch is done.
    VK_CHECK( submit_queue.waitIdle( ) );

    return utils::success( );
}

auto VulkanCommandAndSync::submit_for_present(
    FrameInfo const&           frame,
    RenderFrameSettings const& settings
) -> utils::Result< void >
{
    LTB_CHECK( auto const render_finished_semaphore, this->get_present_semaphore( frame ) );

    auto wait_until_signaled = settings.wait_until_signaled;
    wait_until_signaled.push_back( {
        .semaphore = frame.image_semaphore,
        .stage     = vk::PipelineStageFlagBits::eColorAttachmentOutput,
    } );

    return this->submit(
        frame,
        wait_until_signaled,
        { render_finished_semaphore },
        settings.submit_queue
    );
}

auto VulkanCommandAndSync::submit(
    FrameInfo const&                        frame,
    std::vector< SemaphoreAndStage > const& wait_until_signaled,
    std::vector< vk::Semaphore > const&     signal_when_finished,
    vk::Queue const&                        submit_queue
) -> utils::Result< void >
{
    LTB_CHECK_VALID(
        submit_queue,
        "the frame settings need a submit_queue (e.g. the device's graphics queue)"
    );

    auto const wait_semaphores = wait_until_signaled | std::views::transform( GetSemaphore{ } )
                               | std::ranges::to< std::vector >( );
    auto const wait_stages     = wait_until_signaled | std::views::transform( GetStage{ } )
                               | std::ranges::to< std::vector >( );

    auto const submit_info = vk::SubmitInfo{ }
                                 .setWaitSemaphores( wait_semaphores )
                                 .setWaitDstStageMask( wait_stages )
                                 .setSignalSemaphores( signal_when_finished )
                                 .setCommandBuffers( frame.command_buffer );

    // Reset right before submitting so an early error return can't leave an unsignaled fence.
    auto const fences = std::array{ frame.frame_fence };
    VK_CHECK( device_.resetFences( fences ) );

    if ( auto const result = submit_queue.submit( submit_info, frame.frame_fence );
         vk::Result::eSuccess != result )
    {
        // A failed submission leaves the fence as it was: reset, with nothing to signal it.
        fence_reset_without_submit_ = true;
        return LTB_MAKE_UNEXPECTED_VULKAN_ERROR(
            result,
            "Submitting frame slot {}'s commands to the queue failed: {}",
            frame.frame_index,
            vk::to_string( result )
        );
    }
    fence_reset_without_submit_ = false;

    return utils::success( );
}

auto VulkanCommandAndSync::present_frame(
    FrameInfo const& frame,
    Swapchain const& swapchain,
    vk::Queue const& present_queue
) -> utils::Result< SwapchainStatus >
{
    LTB_CHECK( auto const render_finished_semaphore, this->get_present_semaphore( frame ) );

    auto const present_info = vk::PresentInfoKHR{ }
                                  .setWaitSemaphores( render_finished_semaphore )
                                  .setSwapchains( swapchain.get( ) )
                                  .setImageIndices( frame.image_index );

    switch ( auto const present_result = present_queue.presentKHR( present_info ) )
    {
        using enum vk::Result;
        case eErrorOutOfDateKHR:
        case eSuboptimalKHR:
            // Swapchain needs to be recreated. Not a real error.
            return SwapchainStatus::NeedsRebuild;
        case eSuccess:
            break;
        default:
            return LTB_MAKE_UNEXPECTED_VULKAN_ERROR(
                present_result,
                "Presenting swapchain image {} failed: {}",
                frame.image_index,
                vk::to_string( present_result )
            );
    }

    return SwapchainStatus::UpToDate;
}

auto VulkanCommandAndSync::increment_frame( ) -> void
{
    frame_index_ = compute_next_frame( frame_index_ );
}

auto VulkanCommandAndSync::frame_index( ) const -> uint32
{
    return frame_index_;
}

auto VulkanCommandAndSync::previous_frame( ) const -> uint32
{
    return compute_previous_frame( frame_index_ );
}

auto VulkanCommandAndSync::compute_previous_frame( uint32 const index ) const -> uint32
{
    return previous_frame_index( index, static_cast< uint32 >( command_buffers_.size( ) ) );
}

auto VulkanCommandAndSync::compute_next_frame( uint32 const index ) const -> uint32
{
    return next_frame_index( index, static_cast< uint32 >( command_buffers_.size( ) ) );
}

auto VulkanCommandAndSync::command_pool( ) const -> CommandPool const&
{
    return command_pool_;
}

auto VulkanCommandAndSync::command_pool( ) -> CommandPool&
{
    return command_pool_;
}

auto VulkanCommandAndSync::command_buffers( ) const -> std::vector< CommandBuffer > const&
{
    return command_buffers_;
}

auto VulkanCommandAndSync::command_buffers( ) -> std::vector< CommandBuffer >&
{
    return command_buffers_;
}

auto VulkanCommandAndSync::frame_fences( ) const -> std::vector< Fence > const&
{
    return frame_fences_;
}

auto VulkanCommandAndSync::frame_fences( ) -> std::vector< Fence >&
{
    return frame_fences_;
}

auto VulkanCommandAndSync::frame_semaphores( ) const -> std::vector< Semaphore > const&
{
    return frame_semaphores_;
}

auto VulkanCommandAndSync::frame_semaphores( ) -> std::vector< Semaphore >&
{
    return frame_semaphores_;
}

auto VulkanCommandAndSync::image_semaphores( ) const -> std::vector< Semaphore > const&
{
    return image_semaphores_;
}

auto VulkanCommandAndSync::image_semaphores( ) -> std::vector< Semaphore >&
{
    return image_semaphores_;
}

} // namespace ltb::vlk::objs
