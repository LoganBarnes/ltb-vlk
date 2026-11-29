// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////

// How an app keeps rendering when something fails, written as a test so it keeps working.
// `RecoveringRenderer` is the part an app would copy. What it does with each frame's result:
//
// - `SwapchainStatus::NeedsRebuild`: rebuild the swapchain and carry on.
// - An error: report it and rebuild the swapchain (a failed frame's image can't be
//   presented), then carry on. The next frame starts from scratch.
// - If the rebuild fails too, try again on the next frame.
// - An error of kind `utils::Error::Kind::DeviceLost`, from either: stop. Nothing created
//   from the device works again. The app exits (with an exit code that says why, for the
//   log) and the watchdog starts it again, which also clears any bad state in the driver.
//
// The tests inject each of those failures with `FailVulkanCall`, and check that the
// renderer gets through them without a validation error.

// project
#include "ltb/utils/ignore.hpp"
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/fail_vulkan_call.hpp"
#include "ltb/vlk/gpu_commands.hpp"
#include "ltb/vlk/headless_surface_window.hpp"
#include "ltb/vlk/objs/vulkan_command_and_sync.hpp"
#include "ltb/vlk/objs/vulkan_graphics_pipeline.hpp"
#include "ltb/vlk/objs/vulkan_presentation.hpp"
#include "ltb/vlk/solid_color_pipeline.hpp"

// external
#include <spdlog/spdlog.h>

// standard
#include <cstring>
#include <deque>
#include <map>
#include <string_view>
#include <vector>

namespace ltb::vlk
{
namespace
{

constexpr auto frame_count = 2U;

/// \brief Everything the app creates from the GPU device.
struct GpuObjects
{
    // Declared in creation order, so they are destroyed in reverse.
    objs::VulkanGpu              gpu;
    objs::VulkanPresentation     presentation;
    objs::VulkanCommandAndSync   cmd_and_sync;
    objs::VulkanBuffer           uniforms;
    objs::VulkanGraphicsPipeline pipeline;

    static auto create( window::Window const& window ) -> utils::Result< GpuObjects >
    {
        LTB_CHECK( auto gpu, objs::VulkanGpu::create( window ) );
        LTB_CHECK(
            auto presentation,
            objs::VulkanPresentation::
                create( gpu, { .render_pass = render_pass_settings_2d( vk::Format::eUndefined ) } )
        );
        LTB_CHECK(
            auto cmd_and_sync,
            objs::VulkanCommandAndSync::create(
                gpu,
                {
                    .frame_count = frame_count,
                    .image_count
                    = static_cast< uint32 >( presentation.swapchain( ).images( ).size( ) ),
                }
            )
        );

        constexpr auto color = glm::vec4( 1.0F, 0.0F, 1.0F, 1.0F );
        LTB_CHECK(
            auto uniforms,
            create_mapped_buffer( gpu, sizeof( color ), vk::BufferUsageFlagBits::eUniformBuffer )
        );
        std::memcpy( uniforms.mapped_data( ), &color, sizeof( color ) );

        LTB_CHECK(
            auto pipeline,
            objs::VulkanGraphicsPipeline::
                create( gpu, presentation, solid_color_pipeline_settings( frame_count ) )
        );
        for ( auto const descriptor_set : pipeline.descriptor_sets( ).front( ).get( ) )
        {
            write_buffer_descriptor(
                gpu,
                descriptor_set,
                0U,
                vk::DescriptorType::eUniformBuffer,
                uniforms
            );
        }

        return GpuObjects{
            .gpu          = std::move( gpu ),
            .presentation = std::move( presentation ),
            .cmd_and_sync = std::move( cmd_and_sync ),
            .uniforms     = std::move( uniforms ),
            .pipeline     = std::move( pipeline ),
        };
    }
};

/// \brief Records one frame: the whole swapchain image in the uniform buffer's color.
struct DrawFrame
{
    GpuObjects& objects;

    auto operator( )( objs::FrameInfo const& frame ) const -> utils::Result< void >
    {
        // The render pass ends when `render_pass` goes out of scope.
        LTB_CHECK(
            auto const render_pass,
            objects.presentation.begin_render_pass( {
                .command_buffer = frame.command_buffer,
                .image_index    = frame.image_index,
            } )
        );
        objects.pipeline.bind( frame.command_buffer );
        LTB_CHECK( objects.pipeline.bind_descriptor_sets( frame ) );
        frame.command_buffer.draw( 3U, 1U, 0U, 0U );
        return utils::success( );
    }
};

/// \brief What happened to a frame, and what was done about it.
enum class FrameOutcome
{
    Rendered,

    /// \brief The swapchain no longer matched the surface, so it was rebuilt.
    RebuiltTheSwapchain,

    /// \brief The frame failed, and the swapchain was rebuilt.
    RecoveredFromAnError,

    /// \brief Rebuilding the swapchain failed. The next frame tries again.
    NotRecoveredYet,

    /// \brief The device was lost. Stop rendering and exit.
    DeviceLost,
};

/// \brief Renders frames, and recovers from whatever goes wrong so the next one can work.
class RecoveringRenderer
{
public:
    /// \brief Failing here is a real error: there is nothing to recover to yet.
    static auto create( window::Window const& window ) -> utils::Result< RecoveringRenderer >
    {
        LTB_CHECK( auto objects, GpuObjects::create( window ) );
        return RecoveringRenderer{ std::move( objects ) };
    }

    auto render_frame( ) -> FrameOutcome
    {
        auto const status = objects_.cmd_and_sync.render_frame(
            objects_.presentation.swapchain( ),
            {
                .submit_queue  = objects_.gpu.device( ).queues( ).at( QueueType::Graphics ),
                .present_queue = objects_.gpu.device( ).queues( ).at( QueueType::Surface ),
            },
            DrawFrame{ objects_ }
        );

        if ( !status.has_value( ) )
        {
            return is_lost_device( status.error( ) )
                     ? FrameOutcome::DeviceLost
                     : this->rebuild_swapchain( FrameOutcome::RecoveredFromAnError );
        }
        return ( objs::SwapchainStatus::UpToDate == status.value( ) )
                 ? FrameOutcome::Rendered
                 : this->rebuild_swapchain( FrameOutcome::RebuiltTheSwapchain );
    }

    /// \brief Waits for the GPU to finish, so everything can be destroyed.
    auto wait_until_idle( ) const -> void
    {
        // On a lost device, this reports the loss again, which is fine.
        utils::ignore( objects_.gpu.device( ).get( ).waitIdle( ) );
    }

private:
    explicit RecoveringRenderer( GpuObjects objects )
        : objects_( std::move( objects ) )
    {
    }

    auto rebuild_swapchain( FrameOutcome const rebuilt ) -> FrameOutcome
    {
        auto const result
            = objects_.presentation.rebuild( objects_.gpu, { .rebuild = objs::Rebuild::Always } );
        if ( !result.has_value( ) )
        {
            // Until it is rebuilt, `render_frame` refuses the old swapchain with
            // `NeedsRebuild`, so the next frame tries again.
            return is_lost_device( result.error( ) ) ? FrameOutcome::DeviceLost
                                                     : FrameOutcome::NotRecoveredYet;
        }
        return rebuilt;
    }

    /// \brief Reports `error`, and whether it means the device was lost.
    static auto is_lost_device( utils::Error const& error ) -> bool
    {
        if ( utils::Error::Kind::DeviceLost == error.kind( ) )
        {
            spdlog::error( "The GPU device was lost: {}", error.error_message( ) );
            return true;
        }
        spdlog::warn( "Recovering from: {}", error.error_message( ) );
        return false;
    }

    GpuObjects objects_;
};

/// \brief A Vulkan call that fails during one frame.
struct ScheduledFault
{
    std::string_view       function = { };
    FailVulkanCallSettings settings = { };
};

/// \brief Makes `faults` fail while it renders one frame, and checks that each one did.
auto render_with_faults( RecoveringRenderer& renderer, std::vector< ScheduledFault > const& faults )
    -> FrameOutcome
{
    auto active = std::deque< FailVulkanCall >{ };
    for ( auto const& fault : faults )
    {
        active.emplace_back( fault.function, fault.settings );
    }

    auto const outcome = renderer.render_frame( );

    for ( auto i = 0UZ; i < faults.size( ); ++i )
    {
        EXPECT_GE( active[ i ].times_failed( ), 1U )
            << faults[ i ].function << " was never made to fail";
    }
    return outcome;
}

using RecoveryDemoTest = WindowSurfaceTest;

TEST_F( RecoveryDemoTest, KeepsRenderingUntilTheDeviceIsLost )
{
    auto window   = HeadlessSurfaceWindow{ };
    auto renderer = RecoveringRenderer::create( window );
    ASSERT_TRUE( renderer.has_value( ) ) << renderer.error( ).error_message( );

    auto const faults = std::map< uint32, std::vector< ScheduledFault > >{
        { 3U, { { "vkQueueSubmit", { .calls_to_fail = 1U } } } },
        { 6U, { { "vkQueuePresentKHR" } } },
        { 9U, { { "vkAcquireNextImageKHR", { .result = vk::Result::eErrorOutOfDateKHR } } } },
        // The queue refuses the cleanup after the failed frame too. The next frame does it.
        { 12U, { { "vkQueueSubmit" } } },
        // The swapchain can't be rebuilt for two frames.
        { 15U, { { "vkQueuePresentKHR" }, { "vkCreateSwapchainKHR" } } },
        { 16U, { { "vkCreateSwapchainKHR" } } },
        { 20U, { { "vkQueueSubmit", { .result = vk::Result::eErrorDeviceLost } } } },
    };

    auto const expected = std::map< uint32, FrameOutcome >{
        { 3U, FrameOutcome::RecoveredFromAnError },
        { 6U, FrameOutcome::RecoveredFromAnError },
        { 9U, FrameOutcome::RebuiltTheSwapchain },
        { 12U, FrameOutcome::RecoveredFromAnError },
        { 15U, FrameOutcome::NotRecoveredYet },
        { 16U, FrameOutcome::NotRecoveredYet },
        { 17U, FrameOutcome::RebuiltTheSwapchain },
        { 20U, FrameOutcome::DeviceLost },
    };

    // The app's main loop. On `DeviceLost`, an app returns from `main` here.
    auto frame   = 0U;
    auto outcome = FrameOutcome::Rendered;
    for ( ; FrameOutcome::DeviceLost != outcome; ++frame )
    {
        ASSERT_LE( frame, 20U ) << "the device should have been lost by now";

        outcome = render_with_faults(
            renderer.value( ),
            faults.contains( frame ) ? faults.at( frame ) : std::vector< ScheduledFault >{ }
        );

        auto const expected_outcome
            = expected.contains( frame ) ? expected.at( frame ) : FrameOutcome::Rendered;
        EXPECT_EQ( outcome, expected_outcome ) << "frame " << frame;
    }

    renderer->wait_until_idle( );
}

TEST_F( RecoveryDemoTest, StopsWhenTheDeviceIsLostWhileRebuildingTheSwapchain )
{
    auto window   = HeadlessSurfaceWindow{ };
    auto renderer = RecoveringRenderer::create( window );
    ASSERT_TRUE( renderer.has_value( ) ) << renderer.error( ).error_message( );

    auto const outcome = render_with_faults(
        renderer.value( ),
        {
            { "vkQueuePresentKHR" },
            { "vkCreateSwapchainKHR", { .result = vk::Result::eErrorDeviceLost } },
        }
    );
    EXPECT_EQ( outcome, FrameOutcome::DeviceLost );

    renderer->wait_until_idle( );
}

} // namespace
} // namespace ltb::vlk
