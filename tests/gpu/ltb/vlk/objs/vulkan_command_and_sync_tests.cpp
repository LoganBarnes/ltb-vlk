// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/objs/vulkan_command_and_sync.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/fail_vulkan_call.hpp"
#include "ltb/vlk/headless_gpu_fixture.hpp"
#include "ltb/vlk/headless_surface_window.hpp"
#include "ltb/vlk/objs/vulkan_presentation.hpp"

// standard
#include <algorithm>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>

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

        auto window_gpu = objs::VulkanGpu::create( window_ );
        ASSERT_TRUE( window_gpu.has_value( ) ) << window_gpu.error( ).error_message( );
        window_gpu_.emplace( std::move( window_gpu.value( ) ) );

        // No depth buffer, to keep the render pass simple.
        auto presentation = objs::VulkanPresentation::create(
            *window_gpu_,
            { .render_pass = render_pass_settings_2d( vk::Format::eUndefined ) }
        );
        ASSERT_TRUE( presentation.has_value( ) ) << presentation.error( ).error_message( );
        presentation_.emplace( std::move( presentation.value( ) ) );

        auto cmd_and_sync = create_command_and_sync( *window_gpu_, image_count( ) );
        ASSERT_TRUE( cmd_and_sync.has_value( ) ) << cmd_and_sync.error( ).error_message( );
        cmd_and_sync_.emplace( std::move( cmd_and_sync.value( ) ) );
    }

    void TearDown( ) override
    {
        // The GPU has to be done before the objects are destroyed.
        if ( window_gpu_.has_value( ) )
        {
            EXPECT_EQ( window_gpu_->device( ).get( ).waitIdle( ), vk::Result::eSuccess );
        }
        VulkanCommandAndSyncTest::TearDown( );
    }

    auto image_count( ) -> uint32
    {
        return static_cast< uint32 >( presentation_->swapchain( ).images( ).size( ) );
    }

    auto settings( ) -> objs::RenderFrameSettings
    {
        return {
            .submit_queue  = graphics_queue( *window_gpu_ ),
            .present_queue = window_gpu_->device( ).queues( ).at( QueueType::Surface ),
        };
    }

    template < objs::RecordsFrame Record >
    auto render( Record const& record ) -> utils::Result< objs::SwapchainStatus >
    {
        return cmd_and_sync_->render_frame( presentation_->swapchain( ), settings( ), record );
    }

    /// \brief What an app does when a frame fails or reports `NeedsRebuild`.
    auto rebuild( ) -> utils::Result< void >
    {
        return presentation_->rebuild( *window_gpu_, { .rebuild = objs::Rebuild::Always } );
    }

    auto presentation( ) -> objs::VulkanPresentation&
    {
        return presentation_.value( );
    }

    auto cmd_and_sync( ) -> objs::VulkanCommandAndSync&
    {
        return cmd_and_sync_.value( );
    }

private:
    // Declared in creation order, so they are destroyed in reverse.
    HeadlessSurfaceWindow                       window_       = { };
    std::optional< objs::VulkanGpu >            window_gpu_   = std::nullopt;
    std::optional< objs::VulkanPresentation >   presentation_ = std::nullopt;
    std::optional< objs::VulkanCommandAndSync > cmd_and_sync_ = std::nullopt;
};

TEST_F( RenderFrameTest, RendersAndPresentsFrames )
{
    auto       frames_recorded = 0U;
    auto const recorder        = RecordRenderPass{ presentation( ), frames_recorded };

    // More frames than frame slots or swapchain images, so everything is reused.
    auto const frames_to_run = ( image_count( ) + frame_count ) * 2U;
    for ( auto i = 0U; i < frames_to_run; ++i )
    {
        auto const status = render( recorder );
        ASSERT_TRUE( status.has_value( ) )
            << "frame " << i << ": " << status.error( ).error_message( );
        EXPECT_EQ( status.value( ), objs::SwapchainStatus::UpToDate );
    }
    EXPECT_EQ( frames_recorded, frames_to_run );
}

/// \brief Fails the frames whose number is in `frames_to_fail`, and records the others.
struct RecordOrFail
{
    objs::VulkanPresentation& presentation;
    std::vector< uint32 >     frames_to_fail;
    uint32&                   frames_started;
    uint32&                   frames_recorded;

    auto operator( )( objs::FrameInfo const& frame ) const -> utils::Result< void >
    {
        auto const frame_number = frames_started++;
        if ( std::ranges::find( frames_to_fail, frame_number ) != frames_to_fail.end( ) )
        {
            return LTB_MAKE_UNEXPECTED_ERROR( "frame {} failed", frame_number );
        }
        return RecordRenderPass{ presentation, frames_recorded }( frame );
    }
};

TEST_F( RenderFrameTest, KeepsRenderingAfterAFrameFails )
{
    auto frames_started  = 0U;
    auto frames_recorded = 0U;
    auto failures_seen   = 0U;
    auto rebuilds        = 0U;

    // Fail often enough that every frame slot is abandoned at least once, including two
    // failures in a row.
    auto const recorder = RecordOrFail{
        presentation( ),
        { 1U, 4U, 5U, 9U },
        frames_started,
        frames_recorded,
    };

    constexpr auto calls = 30U;
    for ( auto i = 0U; i < calls; ++i )
    {
        auto const started_before = frames_started;
        auto const slot_before    = cmd_and_sync( ).frame_index( );

        auto const status = render( recorder );

        if ( !status.has_value( ) )
        {
            ++failures_seen;
            EXPECT_EQ( cmd_and_sync( ).frame_index( ), slot_before ) << "the slot is used again";

            // Until the swapchain is rebuilt it is refused, without calling the recorder.
            auto const refused = render( recorder );
            ASSERT_TRUE( refused.has_value( ) ) << refused.error( ).error_message( );
            EXPECT_EQ( refused.value( ), objs::SwapchainStatus::NeedsRebuild );
            EXPECT_EQ( frames_started, started_before + 1U );

            auto const rebuilt = rebuild( );
            ASSERT_TRUE( rebuilt.has_value( ) ) << rebuilt.error( ).error_message( );
            ++rebuilds;
            continue;
        }
        EXPECT_EQ( status.value( ), objs::SwapchainStatus::UpToDate ) << "call " << i;
    }

    EXPECT_EQ( failures_seen, 4U );
    EXPECT_EQ( rebuilds, 4U );
    EXPECT_EQ( frames_recorded, calls - 4U );
}

TEST_F( RenderFrameTest, RenderFrameNeedsBothQueues )
{
    auto       frames_recorded = 0U;
    auto const recorder        = RecordRenderPass{ presentation( ), frames_recorded };

    EXPECT_FALSE(
        cmd_and_sync( ).render_frame( presentation( ).swapchain( ), { }, recorder ).has_value( )
    );
    EXPECT_EQ( frames_recorded, 0U );

    // No image was acquired for the mistake, so nothing has to be rebuilt.
    auto const status = render( recorder );
    ASSERT_TRUE( status.has_value( ) ) << status.error( ).error_message( );
    EXPECT_EQ( status.value( ), objs::SwapchainStatus::UpToDate );
    EXPECT_EQ( frames_recorded, 1U );
}

TEST_F( RenderFrameTest, AFailedAcquireNeedsNoRebuild )
{
    auto       frames_recorded = 0U;
    auto const recorder        = RecordRenderPass{ presentation( ), frames_recorded };

    {
        auto const fault  = FailVulkanCall{ "vkAcquireNextImageKHR" };
        auto const status = render( recorder );
        ASSERT_FALSE( status.has_value( ) );
        EXPECT_EQ( fault.times_failed( ), 1U );
    }
    EXPECT_EQ( frames_recorded, 0U ) << "there was no image to record to";
    EXPECT_EQ( cmd_and_sync( ).frame_index( ), 0U ) << "the slot is used again";

    auto const status = render( recorder );
    ASSERT_TRUE( status.has_value( ) ) << status.error( ).error_message( );
    EXPECT_EQ( status.value( ), objs::SwapchainStatus::UpToDate );
    EXPECT_EQ( frames_recorded, 1U );
}

// If the cleanup after a failed frame fails too, the next frame has to finish it before
// it acquires an image with the semaphore that is still signaled.
TEST_F( RenderFrameTest, FinishesAFailedCleanupBeforeTheNextFrame )
{
    auto       frames_recorded = 0U;
    auto const recorder        = RecordRenderPass{ presentation( ), frames_recorded };

    {
        auto const fault = FailVulkanCall{ "vkQueueSubmit" };
        EXPECT_FALSE( render( recorder ).has_value( ) );
        EXPECT_EQ( fault.times_failed( ), 2U ) << "the frame's submission and its cleanup";

        auto const rebuilt = rebuild( );
        ASSERT_TRUE( rebuilt.has_value( ) ) << rebuilt.error( ).error_message( );

        // The cleanup is tried first. It fails again, so no image is acquired.
        EXPECT_FALSE( render( recorder ).has_value( ) );
        EXPECT_EQ( fault.times_failed( ), 3U );
        EXPECT_EQ( frames_recorded, 1U );
    }

    auto const status = render( recorder );
    ASSERT_TRUE( status.has_value( ) ) << status.error( ).error_message( );
    EXPECT_EQ( status.value( ), objs::SwapchainStatus::UpToDate );
    EXPECT_EQ( frames_recorded, 2U );
}

enum class FrameOutcome
{
    Error,
    NeedsRebuild,
};

/// \brief A Vulkan call in `render_frame` that fails, and what `render_frame` should
///        return when it does.
struct FrameFault
{
    std::string_view       test_name = { };
    std::string_view       function  = { };
    FailVulkanCallSettings settings  = { };
    FrameOutcome           outcome   = FrameOutcome::Error;
};

/// \brief Lets gtest print a fault by name instead of as bytes.
void PrintTo( FrameFault const& fault, std::ostream* const out )
{
    *out << fault.test_name;
}

struct NameFrameFault
{
    auto operator( )( ::testing::TestParamInfo< FrameFault > const& info ) const -> std::string
    {
        return std::string{ info.param.test_name };
    }
};

class RenderFrameFaultTest
    : public RenderFrameTest
    , public ::testing::WithParamInterface< FrameFault >
{
};

// Renders for a while, lets one frame hit the fault, handles the result the way an app
// would (by rebuilding the swapchain), then renders for a while again. A fence that is
// never signaled again makes the test hang until CTest's timeout, and a semaphore left
// signaled is a validation error when it is used again.
TEST_P( RenderFrameFaultTest, KeepsRenderingAfterTheFault )
{
    auto const& fault = GetParam( );

    auto       frames_recorded = 0U;
    auto const recorder        = RecordRenderPass{ presentation( ), frames_recorded };

    // Every slot's fence has been submitted, and the fault hits partway through the slots.
    for ( auto i = 0U; i < ( frame_count + 1U ); ++i )
    {
        auto const status = render( recorder );
        ASSERT_TRUE( status.has_value( ) )
            << "frame " << i << " before the fault: " << status.error( ).error_message( );
    }

    {
        auto const failing = FailVulkanCall{ fault.function, fault.settings };
        auto const status  = render( recorder );
        EXPECT_GE( failing.times_failed( ), 1U ) << "the call never failed";

        if ( FrameOutcome::Error == fault.outcome )
        {
            ASSERT_FALSE( status.has_value( ) );
            EXPECT_NE(
                status.error( ).error_message( ).find( vk::to_string( fault.settings.result ) ),
                std::string::npos
            ) << status.error( ).error_message( );
        }
        else
        {
            ASSERT_TRUE( status.has_value( ) ) << status.error( ).error_message( );
            EXPECT_EQ( status.value( ), objs::SwapchainStatus::NeedsRebuild );
        }
    }

    auto const rebuilt = rebuild( );
    ASSERT_TRUE( rebuilt.has_value( ) ) << rebuilt.error( ).error_message( );

    // More frames than frame slots or swapchain images, so everything is reused.
    auto const frames_to_run = ( image_count( ) + frame_count ) * 2U;
    for ( auto i = 0U; i < frames_to_run; ++i )
    {
        auto const status = render( recorder );
        ASSERT_TRUE( status.has_value( ) )
            << "frame " << i << " after the fault: " << status.error( ).error_message( );
        EXPECT_EQ( status.value( ), objs::SwapchainStatus::UpToDate );
    }
}

INSTANTIATE_TEST_SUITE_P(
    EveryFrameStep,
    RenderFrameFaultTest,
    ::testing::Values(
        FrameFault{
            .test_name = "AcquireFails",
            .function  = "vkAcquireNextImageKHR",
            .outcome   = FrameOutcome::Error,
        },
        FrameFault{
            .test_name = "AcquireReportsOutOfDate",
            .function  = "vkAcquireNextImageKHR",
            .settings  = { .result = vk::Result::eErrorOutOfDateKHR },
            .outcome   = FrameOutcome::NeedsRebuild,
        },
        FrameFault{
            .test_name = "SubmitFailsOnce",
            .function  = "vkQueueSubmit",
            .settings  = { .calls_to_fail = 1U },
            .outcome   = FrameOutcome::Error,
        },
        // Any submit made to clean up after the failed one fails as well.
        FrameFault{
            .test_name = "SubmitKeepsFailing",
            .function  = "vkQueueSubmit",
            .outcome   = FrameOutcome::Error,
        },
        FrameFault{
            .test_name = "PresentFails",
            .function  = "vkQueuePresentKHR",
            .outcome   = FrameOutcome::Error,
        },
        // The presentation engine still presents (and waits for the semaphore).
        FrameFault{
            .test_name = "PresentReportsOutOfDate",
            .function  = "vkQueuePresentKHR",
            .settings  = { .result = vk::Result::eErrorOutOfDateKHR, .call_real_function = true },
            .outcome   = FrameOutcome::NeedsRebuild,
        },
        FrameFault{
            .test_name = "PresentReportsSuboptimal",
            .function  = "vkQueuePresentKHR",
            .settings  = { .result = vk::Result::eSuboptimalKHR, .call_real_function = true },
            .outcome   = FrameOutcome::NeedsRebuild,
        }
    ),
    NameFrameFault{ }
);

/// \brief Submits a frame that waits for `wait_for`.
struct SubmitFrame
{
    objs::VulkanCommandAndSync&                   cmd_and_sync;
    vk::Queue                                     queue;
    std::vector< objs::SemaphoreAndStage > const& wait_for;
    std::vector< objs::FrameInfo >&               frames;

    auto operator( )( ) const -> utils::Result< vk::Semaphore >
    {
        return cmd_and_sync.submit_frame(
            { .submit_queue = queue, .wait_until_signaled = wait_for },
            CountFrames{ frames }
        );
    }
};

/// \brief A frame step that reports a lost device.
class RenderFrameDeviceLostTest
    : public RenderFrameTest
    , public ::testing::WithParamInterface< char const* >
{
};

// The device isn't really lost, so this only checks how the loss is reported.
TEST_P( RenderFrameDeviceLostTest, ReportsALostDeviceAsSuch )
{
    auto       frames_recorded = 0U;
    auto const recorder        = RecordRenderPass{ presentation( ), frames_recorded };

    auto const fault  = FailVulkanCall{ GetParam( ), { .result = vk::Result::eErrorDeviceLost } };
    auto const status = render( recorder );

    ASSERT_FALSE( status.has_value( ) );
    EXPECT_EQ( status.error( ).kind( ), utils::Error::Kind::DeviceLost )
        << status.error( ).error_message( );
}

INSTANTIATE_TEST_SUITE_P(
    EveryFrameStep,
    RenderFrameDeviceLostTest,
    ::testing::Values( "vkAcquireNextImageKHR", "vkQueueSubmit", "vkQueuePresentKHR" )
);

TEST_F( VulkanCommandAndSyncTest, SubmitFrameKeepsWorkingAfterASubmitFails )
{
    auto cmd_and_sync = create_command_and_sync( gpu( ), 0U );
    ASSERT_TRUE( cmd_and_sync.has_value( ) ) << cmd_and_sync.error( ).error_message( );

    auto       frames   = std::vector< objs::FrameInfo >{ };
    auto       wait_for = std::vector< objs::SemaphoreAndStage >{ };
    auto const submit   = SubmitFrame{
        cmd_and_sync.value( ),
        graphics_queue( gpu( ) ),
        wait_for,
        frames,
    };

    // Every slot's fence has been submitted, and the fault hits partway through the slots.
    for ( auto i = 0U; i < ( frame_count + 1U ); ++i )
    {
        auto const finished = submit( );
        ASSERT_TRUE( finished.has_value( ) ) << finished.error( ).error_message( );
        wait_for = { { finished.value( ), vk::PipelineStageFlagBits::eAllCommands } };
    }

    {
        auto const slot_before = cmd_and_sync->frame_index( );
        auto const fault       = FailVulkanCall{ "vkQueueSubmit" };
        EXPECT_FALSE( submit( ).has_value( ) );
        EXPECT_EQ( fault.times_failed( ), 1U );
        EXPECT_EQ( cmd_and_sync->frame_index( ), slot_before ) << "the slot is used again";
    }

    // Nothing waited for the last semaphore yet, so the next frame still waits for it.
    for ( auto i = 0U; i < ( frame_count * 2U ); ++i )
    {
        auto const finished = submit( );
        ASSERT_TRUE( finished.has_value( ) )
            << "frame " << i << " after the fault: " << finished.error( ).error_message( );
        wait_for = { { finished.value( ), vk::PipelineStageFlagBits::eAllCommands } };
    }
    EXPECT_EQ( gpu( ).device( ).get( ).waitIdle( ), vk::Result::eSuccess );
}

} // namespace
} // namespace ltb::vlk
