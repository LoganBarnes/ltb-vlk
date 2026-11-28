// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/objs/vulkan_command_and_sync.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/headless_gpu_fixture.hpp"
#include "ltb/vlk/headless_surface_window.hpp"
#include "ltb/vlk/objs/vulkan_presentation.hpp"

namespace ltb::vlk
{
namespace
{

constexpr auto frame_count = 2U;

/// \brief Records nothing, and remembers what it was called with.
struct CountFrames
{
    std::vector< objs::FrameInfo >& frames;

    auto operator( )( objs::FrameInfo const& frame ) const -> utils::Result< void >
    {
        frames.push_back( frame );
        return utils::success( );
    }
};

struct FailToRecord
{
    auto operator( )( objs::FrameInfo const& ) const -> utils::Result< void >
    {
        return LTB_MAKE_UNEXPECTED_ERROR( "nothing to draw" );
    }
};

class VulkanCommandAndSyncTest : public HeadlessGpuTest
{
protected:
    auto create_command_and_sync( objs::VulkanGpu const& for_gpu, uint32 const image_count )
        -> utils::Result< objs::VulkanCommandAndSync >
    {
        return objs::VulkanCommandAndSync::
            create( for_gpu, { .frame_count = frame_count, .image_count = image_count } );
    }

    auto graphics_queue( objs::VulkanGpu const& for_gpu ) -> vk::Queue
    {
        return for_gpu.device( ).queues( ).at( QueueType::Graphics );
    }
};

TEST_F( VulkanCommandAndSyncTest, NeedsAtLeastOneFrame )
{
    EXPECT_FALSE(
        objs::VulkanCommandAndSync::create( gpu( ), { .frame_count = 0U } ).has_value( )
    );
}

TEST_F( VulkanCommandAndSyncTest, SubmitFrameRecordsSubmitsAndMovesToTheNextSlot )
{
    auto cmd_and_sync = create_command_and_sync( gpu( ), 0U );
    ASSERT_TRUE( cmd_and_sync.has_value( ) ) << cmd_and_sync.error( ).error_message( );

    auto frames   = std::vector< objs::FrameInfo >{ };
    auto wait_for = std::vector< objs::SemaphoreAndStage >{ };

    // More frames than slots, so every slot is waited for and reused.
    for ( auto i = 0U; i < ( frame_count * 3U ); ++i )
    {
        EXPECT_EQ( cmd_and_sync->frame_index( ), i % frame_count );

        auto const finished = cmd_and_sync->submit_frame(
            { .submit_queue = graphics_queue( gpu( ) ), .wait_until_signaled = wait_for },
            CountFrames{ frames }
        );
        ASSERT_TRUE( finished.has_value( ) )
            << "frame " << i << ": " << finished.error( ).error_message( );

        // Each frame waits for the one before it, as the semaphore requires.
        wait_for = { { finished.value( ), vk::PipelineStageFlagBits::eAllCommands } };
    }
    EXPECT_EQ( gpu( ).device( ).get( ).waitIdle( ), vk::Result::eSuccess );

    ASSERT_EQ( frames.size( ), frame_count * 3UZ );
    EXPECT_EQ( frames[ 0 ].frame_index, 0U );
    EXPECT_EQ( frames[ 1 ].frame_index, 1U );
    EXPECT_EQ( frames[ 2 ].frame_index, 0U );
    EXPECT_NE( frames[ 0 ].command_buffer, frames[ 1 ].command_buffer );
    EXPECT_EQ( frames[ 0 ].command_buffer, frames[ 2 ].command_buffer );
}

TEST_F( VulkanCommandAndSyncTest, AnErrorWhileRecordingIsReturnedAndNothingIsSubmitted )
{
    auto cmd_and_sync = create_command_and_sync( gpu( ), 0U );
    ASSERT_TRUE( cmd_and_sync.has_value( ) ) << cmd_and_sync.error( ).error_message( );

    auto const result
        = cmd_and_sync
              ->submit_frame( { .submit_queue = graphics_queue( gpu( ) ) }, FailToRecord{ } );

    ASSERT_FALSE( result.has_value( ) );
    EXPECT_EQ( result.error( ).error_message( ), "nothing to draw" );
    EXPECT_EQ( cmd_and_sync->frame_index( ), 0U ) << "the frame slot is used again";

    // The slot still works.
    auto frames = std::vector< objs::FrameInfo >{ };
    EXPECT_TRUE(
        cmd_and_sync
            ->submit_frame( { .submit_queue = graphics_queue( gpu( ) ) }, CountFrames{ frames } )
            .has_value( )
    );
    EXPECT_EQ( gpu( ).device( ).get( ).waitIdle( ), vk::Result::eSuccess );
}

TEST_F( VulkanCommandAndSyncTest, SubmitFrameNeedsAQueue )
{
    auto cmd_and_sync = create_command_and_sync( gpu( ), 0U );
    ASSERT_TRUE( cmd_and_sync.has_value( ) ) << cmd_and_sync.error( ).error_message( );

    auto frames = std::vector< objs::FrameInfo >{ };
    EXPECT_FALSE( cmd_and_sync->submit_frame( { }, CountFrames{ frames } ).has_value( ) );
}

TEST_F( VulkanCommandAndSyncTest, CommandsRecordedOnceAreSubmittedAsTheyAre )
{
    auto cmd_and_sync = create_command_and_sync( gpu( ), 0U );
    ASSERT_TRUE( cmd_and_sync.has_value( ) ) << cmd_and_sync.error( ).error_message( );

    // Record every slot's (empty) command buffer up front.
    for ( auto i = 0U; i < frame_count; ++i )
    {
        auto const objects = cmd_and_sync->get_frame_objects( i );
        ASSERT_TRUE( objects.has_value( ) ) << objects.error( ).error_message( );
        ASSERT_EQ(
            objects->command_buffer.begin( vk::CommandBufferBeginInfo{ } ),
            vk::Result::eSuccess
        );
        ASSERT_EQ( objects->command_buffer.end( ), vk::Result::eSuccess );
    }
    EXPECT_FALSE( cmd_and_sync->get_frame_objects( frame_count ).has_value( ) );

    // Recording again would be a validation error: the buffers are already recorded and
    // (after the first submission) may still be in use.
    auto frames   = std::vector< objs::FrameInfo >{ };
    auto wait_for = std::vector< objs::SemaphoreAndStage >{ };
    for ( auto i = 0U; i < ( frame_count * 2U ); ++i )
    {
        auto const finished = cmd_and_sync->submit_frame(
            {
                .submit_queue        = graphics_queue( gpu( ) ),
                .commands            = objs::FrameCommands::RecordedOnce,
                .wait_until_signaled = wait_for,
            },
            CountFrames{ frames }
        );
        ASSERT_TRUE( finished.has_value( ) ) << finished.error( ).error_message( );
        wait_for = { { finished.value( ), vk::PipelineStageFlagBits::eAllCommands } };
    }
    EXPECT_EQ( gpu( ).device( ).get( ).waitIdle( ), vk::Result::eSuccess );
    EXPECT_EQ( frames.size( ), frame_count * 2UZ );
}

/// \brief Clears the frame's swapchain image inside a render pass.
struct RecordRenderPass
{
    objs::VulkanPresentation& presentation;
    uint32&                   frames_recorded;

    auto operator( )( objs::FrameInfo const& frame ) const -> utils::Result< void >
    {
        // The render pass ends when `render_pass` goes out of scope.
        LTB_CHECK(
            auto const render_pass,
            presentation.begin_render_pass( {
                .command_buffer = frame.command_buffer,
                .image_index    = frame.image_index,
            } )
        );
        ++frames_recorded;
        return utils::success( );
    }
};

class RenderFrameTest : public VulkanCommandAndSyncTest
{
protected:
    void SetUp( ) override
    {
        VulkanCommandAndSyncTest::SetUp( );
        if ( IsSkipped( ) || HasFatalFailure( ) )
        {
            return;
        }
        if ( !headless_surfaces_are_supported( ) )
        {
            GTEST_SKIP( ) << VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME << " isn't supported";
        }
    }
};

TEST_F( RenderFrameTest, RendersAndPresentsFrames )
{
    auto const window = HeadlessSurfaceWindow{ };

    auto const window_gpu = objs::VulkanGpu::create( window );
    ASSERT_TRUE( window_gpu.has_value( ) ) << window_gpu.error( ).error_message( );

    // No depth buffer, to keep the render pass simple.
    auto presentation = objs::VulkanPresentation::
        create( *window_gpu, { .render_pass = render_pass_settings_2d( vk::Format::eUndefined ) } );
    ASSERT_TRUE( presentation.has_value( ) ) << presentation.error( ).error_message( );

    auto const image_count  = static_cast< uint32 >( presentation->swapchain( ).images( ).size( ) );
    auto       cmd_and_sync = create_command_and_sync( *window_gpu, image_count );
    ASSERT_TRUE( cmd_and_sync.has_value( ) ) << cmd_and_sync.error( ).error_message( );

    auto const settings = objs::RenderFrameSettings{
        .submit_queue  = graphics_queue( *window_gpu ),
        .present_queue = window_gpu->device( ).queues( ).at( QueueType::Surface ),
    };

    // More frames than frame slots or swapchain images, so everything is reused.
    auto       frames_recorded = 0U;
    auto const frames_to_run   = ( image_count + frame_count ) * 2U;
    for ( auto i = 0U; i < frames_to_run; ++i )
    {
        auto const status = cmd_and_sync->render_frame(
            presentation->swapchain( ),
            settings,
            RecordRenderPass{ presentation.value( ), frames_recorded }
        );
        ASSERT_TRUE( status.has_value( ) )
            << "frame " << i << ": " << status.error( ).error_message( );
        EXPECT_EQ( status.value( ), objs::SwapchainStatus::UpToDate );
    }
    EXPECT_EQ( frames_recorded, frames_to_run );

    // The GPU has to be done before the objects above are destroyed.
    EXPECT_EQ( window_gpu->device( ).get( ).waitIdle( ), vk::Result::eSuccess );
}

TEST_F( RenderFrameTest, RenderFrameNeedsBothQueues )
{
    auto const window = HeadlessSurfaceWindow{ };

    auto const window_gpu = objs::VulkanGpu::create( window );
    ASSERT_TRUE( window_gpu.has_value( ) ) << window_gpu.error( ).error_message( );
    auto presentation = objs::VulkanPresentation::
        create( *window_gpu, { .render_pass = render_pass_settings_2d( vk::Format::eUndefined ) } );
    ASSERT_TRUE( presentation.has_value( ) ) << presentation.error( ).error_message( );
    auto cmd_and_sync = create_command_and_sync( *window_gpu, 0U );
    ASSERT_TRUE( cmd_and_sync.has_value( ) ) << cmd_and_sync.error( ).error_message( );

    auto frames_recorded = 0U;
    EXPECT_FALSE( cmd_and_sync
                      ->render_frame(
                          presentation->swapchain( ),
                          { },
                          RecordRenderPass{ presentation.value( ), frames_recorded }
                      )
                      .has_value( ) );

    EXPECT_EQ( window_gpu->device( ).get( ).waitIdle( ), vk::Result::eSuccess );
}

} // namespace
} // namespace ltb::vlk
