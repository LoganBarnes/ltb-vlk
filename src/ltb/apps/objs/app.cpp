// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "app.hpp"

// project
#include "ltb/exec/app_defaults.hpp"
#include "ltb/vlk/buffer_utils.hpp"
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device_memory_utils.hpp"
#include "ltb/vlk/ltb_vlk_config.hpp"

// external
#include "ltb/cam/camera_2d.hpp"
#include "ltb/window/glfw_context.hpp"
#include "ltb/window/glfw_window.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <spdlog/spdlog.h>

namespace ltb
{
namespace
{

auto update_model_uniforms( utils::Duration const& duration_since_start, float32 const scale )
{
    auto const& time_seconds = utils::to_seconds< float32 >( duration_since_start );

    auto const     rotation_angle = time_seconds * glm::radians( 90.0F ) * scale;
    constexpr auto rotation_axis  = glm::vec3( 0.0F, 0.0F, 1.0F );

    return ObjsAppPipeline::MeshPushConstants{
        .transform = glm::rotate( glm::identity< glm::mat4 >( ), rotation_angle, rotation_axis ),
    };
}

auto update_camera_uniforms( vk::Extent2D const& extent )
{
    constexpr auto eye    = glm::vec3( 2.0F, 2.0F, 2.0F );
    constexpr auto center = glm::vec3( 0.0F, 0.0F, 0.0F );
    constexpr auto up     = glm::vec3( 0.0F, 0.0F, 1.0F );

    auto const view_from_model = glm::lookAt( eye, center, up );

    auto const aspect_ratio
        = static_cast< float32 >( extent.width ) / static_cast< float32 >( extent.height );
    constexpr auto fov_y      = glm::radians( 45.0F );
    constexpr auto near_plane = 0.1F;
    constexpr auto far_plane  = 10.0F;

    auto clip_from_view = glm::perspective( fov_y, aspect_ratio, near_plane, far_plane );

    // OpenGL -> Vulkan coordinate system adjustment
    clip_from_view[ 1 ][ 1 ] *= -1;

    return cam::CameraRenderParams{
        .view_from_world = view_from_model,
        .clip_from_view  = clip_from_view,
        .clip_from_world = clip_from_view * view_from_model,
    };
}

/// \brief One range per frame in flight, each holding the camera's matrices.
auto create_camera_ubo( vlk::objs::VulkanGpu const& gpu )
    -> utils::Result< vlk::objs::VulkanBuffer >
{
    // Each frame's range is bound with its own descriptor offset, which must be aligned.
    auto const ubo_alignment
        = gpu.physical_device( ).properties( ).limits.minUniformBufferOffsetAlignment;

    auto camera_buffer_layout = vlk::MemoryLayout{ };
    vlk::append_memory_size_n(
        camera_buffer_layout,
        { sizeof( cam::CameraRenderParams ), ubo_alignment },
        exec::max_frames_in_flight
    );

    return vlk::objs::VulkanBuffer::create(
        gpu,
        {
            .layout       = std::move( camera_buffer_layout ),
            .buffer_usage = vk::BufferUsageFlagBits::eUniformBuffer,
            .memory_properties
            = vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent,
            .store_mapped_value = true,
        }
    );
}

/// \brief Writes the camera for a window of size `extent` to every frame's range.
auto set_camera_buffers( vlk::objs::VulkanBuffer const& camera_ubo, vk::Extent2D const& extent )
    -> utils::Result< void >
{
    auto const ubo = update_camera_uniforms( extent );

    for ( auto const& memory_range : camera_ubo.layout( ).ranges )
    {
        auto* dst_data = camera_ubo.mapped_data( ) + memory_range.offset;
        LTB_CHECK_VALID( memory_range.size >= sizeof( ubo ) );
        LTB_CHECK_VALID( std::memcpy( dst_data, &ubo, sizeof( ubo ) ) == dst_data );
    }

    return utils::success( );
}

auto square_mesh( float32 const z ) -> ObjsAppPipeline::TriangleMesh
{
    return {
        .positions = {
            { -0.5F, -0.5F, z },
            { +0.5F, -0.5F, z },
            { +0.5F, +0.5F, z },
            { -0.5F, +0.5F, z },
        },
        .colors = {
            { 1.0F, 0.0F, 0.0F },
            { 0.0F, 1.0F, 0.0F },
            { 0.0F, 0.0F, 1.0F },
            { 1.0F, 1.0F, 1.0F },
        },
        .indices = { 0U, 1U, 2U, 2U, 3U, 0U },
    };
}

} // namespace

ObjsApp::ObjsApp(
    vlk::objs::VulkanGpu                      gpu,
    vk::Queue const                           graphics_queue,
    vk::Queue const                           present_queue,
    vlk::objs::VulkanPresentation             presentation,
    vlk::objs::VulkanBuffer                   camera_ubo,
    ObjsAppPipeline                           graphics,
    vlk::objs::VulkanCommandAndSync           cmd_and_sync,
    ObjsAppPipeline::MeshPushConstants* const top_model_uniforms,
    ObjsAppPipeline::MeshPushConstants* const bottom_model_uniforms
)
    : gpu_( std::move( gpu ) )
    , graphics_queue_( graphics_queue )
    , present_queue_( present_queue )
    , presentation_( std::move( presentation ) )
    , camera_ubo_( std::move( camera_ubo ) )
    , graphics_( std::move( graphics ) )
    , cmd_and_sync_( std::move( cmd_and_sync ) )
    , top_model_uniforms_( top_model_uniforms )
    , bottom_model_uniforms_( bottom_model_uniforms )
{
}

auto ObjsApp::create( window::Window const& window ) -> utils::Result< ObjsApp >
{
    LTB_CHECK( auto gpu, vlk::objs::VulkanGpu::create( window ) );

    auto const& queues = gpu.device( ).queues( );
    LTB_CHECK_VALID( queues.contains( vlk::QueueType::Graphics ) );
    LTB_CHECK_VALID( queues.contains( vlk::QueueType::Surface ) );
    auto const graphics_queue = queues.at( vlk::QueueType::Graphics );
    auto const present_queue  = queues.at( vlk::QueueType::Surface );

    LTB_CHECK( auto presentation, vlk::objs::VulkanPresentation::create( gpu ) );

    LTB_CHECK( auto camera_ubo, create_camera_ubo( gpu ) );
    LTB_CHECK( set_camera_buffers( camera_ubo, presentation.swapchain( ).settings( ).extent ) );

    LTB_CHECK(
        auto graphics,
        ObjsAppPipeline::create(
            gpu,
            presentation,
            { .frame_count = exec::max_frames_in_flight, .camera_ubo = camera_ubo }
        )
    );

    LTB_CHECK(
        auto cmd_and_sync,
        vlk::objs::VulkanCommandAndSync::create(
            gpu,
            {
                .frame_count = exec::max_frames_in_flight,
                .image_count = static_cast< uint32 >( presentation.swapchain( ).images( ).size( ) ),
                .command_pool = { .queue_type = vlk::QueueType::Graphics },
            }
        )
    );

    LTB_CHECK(
        auto* const top_model_uniforms,
        graphics.add_mesh( gpu, square_mesh( +0.0F ), cmd_and_sync.command_pool( ), graphics_queue )
    );
    LTB_CHECK(
        auto* const bottom_model_uniforms,
        graphics.add_mesh( gpu, square_mesh( -0.5F ), cmd_and_sync.command_pool( ), graphics_queue )
    );

    return ObjsApp{
        std::move( gpu ),
        graphics_queue,
        present_queue,
        std::move( presentation ),
        std::move( camera_ubo ),
        std::move( graphics ),
        std::move( cmd_and_sync ),
        top_model_uniforms,
        bottom_model_uniforms,
    };
}

auto ObjsApp::fixed_step_update( exec::UpdateLoopStatus const& status ) -> exec::UpdateRequests
{
    *top_model_uniforms_    = update_model_uniforms( status.cumulative_time, +1.0F );
    *bottom_model_uniforms_ = update_model_uniforms( status.cumulative_time, -1.0F );

    return status.requests;
}

auto ObjsApp::frame_update( exec::UpdateLoopStatus const& status ) -> exec::UpdateRequests
{
    if ( auto result = this->render( ); !result )
    {
        spdlog::error( "ObjsApp::render() failed: {}", result.error( ).debug_error_message( ) );

        // Stop instead of failing (and logging) every frame.
        auto requests             = status.requests;
        requests.exit_update_loop = true;
        return requests;
    }

    return status.requests;
}

auto ObjsApp::on_resize( glm::ivec2 const size ) -> utils::Result< void >
{
    utils::ignore( size );
    return this->rebuild_presentation( vlk::objs::Rebuild::IfSizeChanged );
}

auto ObjsApp::rebuild_presentation( vlk::objs::Rebuild const rebuild ) -> utils::Result< void >
{
    VK_CHECK( gpu_.device( ).get( ).waitIdle( ) );

    LTB_CHECK( presentation_.rebuild( gpu_, { .rebuild = rebuild } ) );
    LTB_CHECK( set_camera_buffers( camera_ubo_, presentation_.swapchain( ).settings( ).extent ) );

    return utils::success( );
}

auto ObjsApp::clean_up( ) -> utils::Result< void >
{
    VK_CHECK( gpu_.device( ).get( ).waitIdle( ) );

    return utils::success( );
}

auto ObjsApp::render( ) -> utils::Result< void >
{
    LTB_CHECK( auto const maybe_frame, cmd_and_sync_.start_frame( presentation_.swapchain( ) ) );

    if ( !maybe_frame.has_value( ) )
    {
        // The swapchain is out of date.
        return this->rebuild_presentation( vlk::objs::Rebuild::Always );
    }

    auto const& frame = maybe_frame.value( );

    LTB_CHECK( this->record_render_commands( frame ) );
    LTB_CHECK( cmd_and_sync_.end_frame( frame, graphics_queue_ ) );
    LTB_CHECK(
        auto const swapchain_status,
        cmd_and_sync_.present_frame( frame, presentation_.swapchain( ), present_queue_ )
    );
    cmd_and_sync_.increment_frame( );

    if ( vlk::objs::SwapchainStatus::NeedsRebuild == swapchain_status )
    {
        return this->rebuild_presentation( vlk::objs::Rebuild::Always );
    }
    return utils::success( );
}

auto ObjsApp::record_render_commands( vlk::objs::FrameInfo const& frame ) -> utils::Result< void >
{
    VK_CHECK( frame.command_buffer.begin( vk::CommandBufferBeginInfo{ } ) );

    LTB_CHECK( presentation_.begin_render_pass( {
        .command_buffer    = frame.command_buffer,
        .image_index       = frame.image_index,
        .color_clear_value = { 0.35F, 0.35F, 0.35F, 1.0F },
    } ) );

    graphics_.pipeline( ).bind( frame.command_buffer );

    LTB_CHECK( graphics_.pipeline( ).bind_descriptor_sets( frame ) );

    LTB_CHECK( graphics_.draw_meshes( frame ) );

    frame.command_buffer.endRenderPass( );

    VK_CHECK( frame.command_buffer.end( ) );

    return utils::success( );
}

} // namespace ltb
