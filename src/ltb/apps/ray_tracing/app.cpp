// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "app.hpp"

// project
#include "ltb/exec/app_defaults.hpp"
#include "ltb/rt/ray_tracing_setup.hpp"
#include "ltb/vlk/buffer_utils.hpp"
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device_memory_utils.hpp"
#include "ltb/vlk/ltb_vlk_config.hpp"

// external
#include <glm/gtc/matrix_transform.hpp>
#include <spdlog/spdlog.h>

// standard
#include <array>
#include <cmath>
#include <cstring>

namespace ltb
{
namespace
{

constexpr auto target_format = vk::Format::eR8G8B8A8Unorm;

// Both pipelines use the image in the same layout, so it never has to change.
constexpr auto target_layout = vk::ImageLayout::eGeneral;

using Position = glm::vec3;
using Index    = uint32;

/// \brief A box with sides of length 1, centered on the origin.
constexpr auto box_positions = std::array< Position, 8U >{
    Position{ -0.5F, -0.5F, -0.5F },
    Position{ +0.5F, -0.5F, -0.5F },
    Position{ +0.5F, +0.5F, -0.5F },
    Position{ -0.5F, +0.5F, -0.5F },
    Position{ -0.5F, -0.5F, +0.5F },
    Position{ +0.5F, -0.5F, +0.5F },
    Position{ +0.5F, +0.5F, +0.5F },
    Position{ -0.5F, +0.5F, +0.5F },
};

constexpr auto box_indices = std::array< Index, 36U >{
    0U, 2U, 1U, 0U, 3U, 2U, // bottom
    4U, 5U, 6U, 4U, 6U, 7U, // top
    0U, 1U, 5U, 0U, 5U, 4U, // front
    2U, 3U, 7U, 2U, 7U, 6U, // back
    1U, 2U, 6U, 1U, 6U, 5U, // right
    3U, 0U, 4U, 3U, 4U, 7U, // left
};

/// \brief The box's positions followed by its indices, where the ray tracing shaders and
///        the acceleration structure build can read them.
auto create_box_mesh( vlk::objs::VulkanGpu const& gpu ) -> utils::Result< vlk::objs::VulkanBuffer >
{
    // Each range is bound to the hit shader with its own descriptor offset, which must
    // be aligned.
    auto const alignment
        = gpu.physical_device( ).properties( ).limits.minStorageBufferOffsetAlignment;

    auto layout = vlk::MemoryLayout{ };
    vlk::append_memory_size( layout, { sizeof( box_positions ), alignment } );
    vlk::append_memory_size( layout, { sizeof( box_indices ), alignment } );

    LTB_CHECK(
        auto mesh,
        vlk::objs::VulkanBuffer::create(
            gpu,
            {
                .layout = std::move( layout ),
                .buffer_usage
                = vk::BufferUsageFlagBits::eStorageBuffer
                | vk::BufferUsageFlagBits::eShaderDeviceAddress
                | vk::BufferUsageFlagBits::eAccelerationStructureBuildInputReadOnlyKHR,
                .memory_properties  = vk::MemoryPropertyFlagBits::eHostVisible
                                    | vk::MemoryPropertyFlagBits::eHostCoherent,
                .store_mapped_value = true,
            }
        )
    );

    auto const& ranges = mesh.layout( ).ranges;
    std::memcpy(
        mesh.mapped_data( ) + ranges[ 0 ].offset,
        box_positions.data( ),
        sizeof( box_positions )
    );
    std::memcpy(
        mesh.mapped_data( ) + ranges[ 1 ].offset,
        box_indices.data( ),
        sizeof( box_indices )
    );

    return mesh;
}

/// \brief Describes the mesh `create_box_mesh` made to the acceleration structure build.
auto box_geometry( vlk::objs::VulkanGpu const& gpu, vlk::objs::VulkanBuffer const& mesh )
    -> vlk::TriangleGeometry
{
    auto const  address = vlk::buffer_device_address( gpu.device( ), mesh.buffer( ) );
    auto const& ranges  = mesh.layout( ).ranges;

    return {
        .vertices       = address + ranges[ 0 ].offset,
        .vertex_stride  = sizeof( Position ),
        .vertex_count   = static_cast< uint32 >( box_positions.size( ) ),
        .indices        = address + ranges[ 1 ].offset,
        .triangle_count = static_cast< uint32 >( box_indices.size( ) / 3U ),
    };
}

/// \brief A box of the given size standing on the floor at ( x, y ), turned around the
///        vertical axis.
auto box_on_floor( glm::vec2 const position, glm::vec3 const size, float32 const turn_degrees )
    -> glm::mat4
{
    constexpr auto vertical = glm::vec3( 0.0F, 0.0F, 1.0F );

    auto transform = glm::identity< glm::mat4 >( );
    transform      = glm::translate( transform, glm::vec3( position, size.z * 0.5F ) );
    transform      = glm::rotate( transform, glm::radians( turn_degrees ), vertical );
    return glm::scale( transform, size );
}

/// \brief The floor (which `ray_tracing/scene.rchit` expects to have index 0) and the
///        boxes standing on it. Each is the same box, stretched and moved into place.
auto scene_instances( vlk::AccelerationStructure const& box )
    -> std::vector< vk::AccelerationStructureInstanceKHR >
{
    constexpr auto floor_size      = glm::vec3( 16.0F, 16.0F, 0.2F );
    constexpr auto floor_thickness = glm::vec3( 0.0F, 0.0F, -floor_size.z );

    // Lowered so its top is at height 0.
    auto const floor = glm::translate( glm::identity< glm::mat4 >( ), floor_thickness )
                     * box_on_floor( { 0.0F, 0.0F }, floor_size, 0.0F );

    auto const transforms = std::array{
        floor,
        box_on_floor( { +1.6F, +0.2F }, { 0.9F, 0.9F, 0.9F }, 20.0F ),
        box_on_floor( { -0.4F, +1.7F }, { 0.7F, 0.7F, 1.6F }, 50.0F ),
        box_on_floor( { -1.7F, -0.6F }, { 1.1F, 0.6F, 0.6F }, -15.0F ),
        box_on_floor( { +0.0F, +0.0F }, { 0.8F, 0.8F, 2.2F }, 35.0F ), // The mirror.
        box_on_floor( { +0.6F, -1.8F }, { 0.5F, 0.5F, 0.5F }, 70.0F ),
    };

    auto instances = std::vector< vk::AccelerationStructureInstanceKHR >{ };
    for ( auto index = 0U; index < transforms.size( ); ++index )
    {
        // The index tells the hit shader which color to use.
        instances.push_back( vlk::make_instance( box, transforms[ index ], index ) );
    }
    return instances;
}

auto create_ray_tracing_pipeline(
    vlk::objs::VulkanGpu const&     gpu,
    vlk::RayTracingFunctions const& functions
) -> utils::Result< vlk::RayTracingPipeline >
{
    auto const shader_dir = vlk::config::spirv_dir_path( ) / "ray_tracing";

    auto const binding =
        []( uint32 const index, vk::DescriptorType const type, vk::ShaderStageFlags const stages ) {
            return vk::DescriptorSetLayoutBinding{ }
                .setBinding( index )
                .setDescriptorType( type )
                .setDescriptorCount( 1U )
                .setStageFlags( stages );
        };

    using enum vk::DescriptorType;
    using enum vk::ShaderStageFlagBits;

    return vlk::RayTracingPipeline::create(
        gpu,
        functions,
        {
            .ray_generation = { .spirv_file = shader_dir / "scene.rgen.spv" },
            // In the order `scene.rgen` refers to them.
            .miss = {
                { .spirv_file = shader_dir / "scene.rmiss.spv" },
                { .spirv_file = shader_dir / "shadow.rmiss.spv" },
            },
            .closest_hit = { { .spirv_file = shader_dir / "scene.rchit.spv" } },
            .uniform_bindings = {
                binding( 0U, eAccelerationStructureKHR, eRaygenKHR ),
                binding( 1U, eStorageImage, eRaygenKHR ),
                binding( 2U, eStorageBuffer, eClosestHitKHR ),
                binding( 3U, eStorageBuffer, eClosestHitKHR ),
            },
            .uniform_push_constants = {
                vk::PushConstantRange{ }
                    .setStageFlags( eRaygenKHR )
                    .setSize( sizeof( glm::vec4 ) * 5U ),
            },
        }
    );
}

/// \brief Points the pipeline at the scene and at the mesh every instance in it uses.
///        These never change, unlike the image (see `RayTracingApp::use_target`).
auto write_scene_descriptors(
    vlk::objs::VulkanGpu const&       gpu,
    vlk::RayTracingPipeline const&    pipeline,
    vlk::AccelerationStructure const& scene,
    vlk::objs::VulkanBuffer const&    box_mesh
) -> void
{
    auto const scene_info
        = vk::WriteDescriptorSetAccelerationStructureKHR{ }.setAccelerationStructures(
            scene.get( )
        );

    auto const& ranges         = box_mesh.layout( ).ranges;
    auto const  positions_info = vk::DescriptorBufferInfo{ }
                                     .setBuffer( box_mesh.buffer( ).get( ) )
                                     .setOffset( ranges[ 0 ].offset )
                                     .setRange( ranges[ 0 ].size );
    auto const  indices_info   = vk::DescriptorBufferInfo{ }
                                     .setBuffer( box_mesh.buffer( ).get( ) )
                                     .setOffset( ranges[ 1 ].offset )
                                     .setRange( ranges[ 1 ].size );

    auto const set    = pipeline.descriptor_set( );
    auto const writes = std::array{
        // The acceleration structure is passed in an extension struct, so its count is
        // set by hand.
        vk::WriteDescriptorSet{ }
            .setDstSet( set )
            .setDstBinding( 0U )
            .setDescriptorType( vk::DescriptorType::eAccelerationStructureKHR )
            .setDescriptorCount( 1U )
            .setPNext( &scene_info ),
        vk::WriteDescriptorSet{ }
            .setDstSet( set )
            .setDstBinding( 2U )
            .setDescriptorType( vk::DescriptorType::eStorageBuffer )
            .setBufferInfo( positions_info ),
        vk::WriteDescriptorSet{ }
            .setDstSet( set )
            .setDstBinding( 3U )
            .setDescriptorType( vk::DescriptorType::eStorageBuffer )
            .setBufferInfo( indices_info ),
    };
    gpu.device( ).get( ).updateDescriptorSets( writes, { } );
}

/// \brief Draws the ray traced image over the whole window.
auto create_display_pipeline(
    vlk::objs::VulkanGpu const&          gpu,
    vlk::objs::VulkanPresentation const& presentation
) -> utils::Result< vlk::objs::VulkanGraphicsPipeline >
{
    auto pipeline_settings = vlk::GraphicsPipelineSettings{ };
    pipeline_settings.rasterizer.setCullMode( vk::CullModeFlagBits::eNone );

    return vlk::objs::VulkanGraphicsPipeline::create( gpu, presentation, {
        .shader_modules = {
            {
                .spirv_file = vlk::config::spirv_dir_path( ) / "share" / "fullscreen.vert.spv",
                .stage      = vk::ShaderStageFlagBits::eVertex,
            },
            {
                .spirv_file = vlk::config::spirv_dir_path( ) / "share" / "tile.frag.spv",
                .stage      = vk::ShaderStageFlagBits::eFragment,
            },
        },
        .descriptor_set_count = exec::max_frames_in_flight,
        .uniform_binding_sets = {
            {
                vk::DescriptorSetLayoutBinding{ }
                    .setBinding( 0U )
                    .setDescriptorType( vk::DescriptorType::eCombinedImageSampler )
                    .setDescriptorCount( 1U )
                    .setStageFlags( vk::ShaderStageFlagBits::eFragment ),
            },
        },
        .pipeline = std::move( pipeline_settings ),
    } );
}

/// \brief A barrier for the whole of `image`, which stays in `target_layout`.
auto target_barrier(
    vk::Image const       image,
    vk::ImageLayout const old_layout,
    vk::AccessFlags const src_access,
    vk::AccessFlags const dst_access
) -> vk::ImageMemoryBarrier
{
    return vk::ImageMemoryBarrier{ }
        .setSrcAccessMask( src_access )
        .setDstAccessMask( dst_access )
        .setOldLayout( old_layout )
        .setNewLayout( target_layout )
        .setSrcQueueFamilyIndex( vk::QueueFamilyIgnored )
        .setDstQueueFamilyIndex( vk::QueueFamilyIgnored )
        .setImage( image )
        .setSubresourceRange(
            vk::ImageSubresourceRange{ }
                .setAspectMask( vk::ImageAspectFlagBits::eColor )
                .setLevelCount( 1U )
                .setLayerCount( 1U )
        );
}

} // namespace

RayTracingApp::RayTracingApp(
    vlk::objs::VulkanGpu              gpu,
    vk::Queue const                   graphics_queue,
    vk::Queue const                   present_queue,
    vlk::objs::VulkanPresentation     presentation,
    vlk::objs::VulkanCommandAndSync   cmd_and_sync,
    vlk::objs::VulkanBuffer           box_mesh,
    vlk::AccelerationStructure        box,
    vlk::AccelerationStructure        scene,
    vlk::RayTracingPipeline           ray_tracing,
    vk::UniqueSampler                 sampler,
    vlk::objs::VulkanGraphicsPipeline display,
    Target                            target
)
    : gpu_( std::move( gpu ) )
    , graphics_queue_( graphics_queue )
    , present_queue_( present_queue )
    , presentation_( std::move( presentation ) )
    , cmd_and_sync_( std::move( cmd_and_sync ) )
    , box_mesh_( std::move( box_mesh ) )
    , box_( std::move( box ) )
    , scene_( std::move( scene ) )
    , ray_tracing_( std::move( ray_tracing ) )
    , sampler_( std::move( sampler ) )
    , display_( std::move( display ) )
    , target_( std::move( target ) )
{
}

auto RayTracingApp::create( window::Window const& window ) -> utils::Result< RayTracingApp >
{
    auto gpu_settings = vlk::objs::VulkanGpuSettings{ };
    vlk::enable_ray_tracing( gpu_settings );

    auto gpu_result = vlk::objs::VulkanGpu::create( window, std::move( gpu_settings ) );
    if ( !gpu_result )
    {
        return std::unexpected(
            utils::Error::append_message(
                gpu_result.error( ),
                "\nThis app needs a GPU and driver with VK_KHR_ray_tracing_pipeline and "
                "VK_KHR_acceleration_structure"
            )
        );
    }
    auto gpu = std::move( gpu_result.value( ) );

    LTB_CHECK( auto const functions, vlk::RayTracingFunctions::create( gpu.device( ) ) );

    auto const& queues = gpu.device( ).queues( );
    LTB_CHECK_VALID( queues.contains( vlk::QueueType::Graphics ) );
    LTB_CHECK_VALID( queues.contains( vlk::QueueType::Surface ) );
    auto const graphics_queue = queues.at( vlk::QueueType::Graphics );
    auto const present_queue  = queues.at( vlk::QueueType::Surface );

    LTB_CHECK( auto presentation, vlk::objs::VulkanPresentation::create( gpu ) );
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

    LTB_CHECK( auto box_mesh, create_box_mesh( gpu ) );
    LTB_CHECK(
        auto box,
        vlk::AccelerationStructure::create_bottom_level(
            gpu,
            functions,
            cmd_and_sync.command_pool( ),
            graphics_queue,
            box_geometry( gpu, box_mesh )
        )
    );
    LTB_CHECK(
        auto scene,
        vlk::AccelerationStructure::create_top_level(
            gpu,
            functions,
            cmd_and_sync.command_pool( ),
            graphics_queue,
            scene_instances( box )
        )
    );

    LTB_CHECK( auto ray_tracing, create_ray_tracing_pipeline( gpu, functions ) );
    write_scene_descriptors( gpu, ray_tracing, scene, box_mesh );

    VK_CHECK(
        auto sampler,
        gpu.device( ).get( ).createSamplerUnique(
            vk::SamplerCreateInfo{ }
                .setMagFilter( vk::Filter::eNearest )
                .setMinFilter( vk::Filter::eNearest )
                .setAddressModeU( vk::SamplerAddressMode::eClampToEdge )
                .setAddressModeV( vk::SamplerAddressMode::eClampToEdge )
                .setAddressModeW( vk::SamplerAddressMode::eClampToEdge )
        )
    );
    LTB_CHECK( auto display, create_display_pipeline( gpu, presentation ) );

    LTB_CHECK( auto target, create_target( gpu, presentation.swapchain( ).settings( ).extent ) );
    use_target( gpu, ray_tracing, display, sampler.get( ), target );

    return RayTracingApp{
        std::move( gpu ),
        graphics_queue,
        present_queue,
        std::move( presentation ),
        std::move( cmd_and_sync ),
        std::move( box_mesh ),
        std::move( box ),
        std::move( scene ),
        std::move( ray_tracing ),
        std::move( sampler ),
        std::move( display ),
        std::move( target ),
    };
}

auto RayTracingApp::create_target( vlk::objs::VulkanGpu const& gpu, vk::Extent2D const extent )
    -> utils::Result< Target >
{
    LTB_CHECK(
        auto image,
        vlk::objs::VulkanImage::create(
            gpu,
            {
                .image = {
                    .extent = { extent.width, extent.height, 1U },
                    .format = target_format,
                    .usage  = vk::ImageUsageFlagBits::eStorage | vk::ImageUsageFlagBits::eSampled,
                },
                .memory_properties = vk::MemoryPropertyFlagBits::eDeviceLocal,
            }
        )
    );
    LTB_CHECK(
        auto view,
        vlk::ImageView::
            create( gpu.device( ), { .image = image.image( ).get( ), .format = target_format } )
    );
    return Target{ std::move( image ), std::move( view ) };
}

auto RayTracingApp::use_target(
    vlk::objs::VulkanGpu const&              gpu,
    vlk::RayTracingPipeline const&           ray_tracing,
    vlk::objs::VulkanGraphicsPipeline const& display,
    vk::Sampler const                        sampler,
    Target const&                            target
) -> void
{
    auto const write_info = vk::DescriptorImageInfo{ }
                                .setImageView( target.view.get( ) )
                                .setImageLayout( target_layout );
    auto const read_info  = vk::DescriptorImageInfo{ }
                                .setSampler( sampler )
                                .setImageView( target.view.get( ) )
                                .setImageLayout( target_layout );

    auto writes = std::vector{
        vk::WriteDescriptorSet{ }
            .setDstSet( ray_tracing.descriptor_set( ) )
            .setDstBinding( 1U )
            .setDescriptorType( vk::DescriptorType::eStorageImage )
            .setImageInfo( write_info ),
    };

    // The display pipeline has a set for each frame in flight, which all show this image.
    for ( auto const& frame_set : display.descriptor_sets( ).front( ).get( ) )
    {
        writes.push_back(
            vk::WriteDescriptorSet{ }
                .setDstSet( frame_set )
                .setDstBinding( 0U )
                .setDescriptorType( vk::DescriptorType::eCombinedImageSampler )
                .setImageInfo( read_info )
        );
    }

    gpu.device( ).get( ).updateDescriptorSets( writes, { } );
}

auto RayTracingApp::fixed_step_update( exec::UpdateLoopStatus const& status )
    -> exec::UpdateRequests
{
    constexpr auto seconds_per_orbit = 24.0F;

    auto const seconds = utils::to_seconds< float32 >( status.cumulative_time );
    camera_angle_      = glm::two_pi< float32 >( ) * ( seconds / seconds_per_orbit );

    return status.requests;
}

auto RayTracingApp::frame_update( exec::UpdateLoopStatus const& status ) -> exec::UpdateRequests
{
    if ( auto result = this->render( ); !result )
    {
        spdlog::
            error( "RayTracingApp::render() failed: {}", result.error( ).debug_error_message( ) );

        // Stop instead of failing (and logging) every frame.
        auto requests             = status.requests;
        requests.exit_update_loop = true;
        return requests;
    }

    return status.requests;
}

auto RayTracingApp::on_resize( glm::ivec2 const size ) -> utils::Result< void >
{
    utils::ignore( size );
    return this->rebuild_presentation( vlk::objs::Rebuild::IfSizeChanged );
}

auto RayTracingApp::rebuild_presentation( vlk::objs::Rebuild const rebuild )
    -> utils::Result< void >
{
    VK_CHECK( gpu_.device( ).get( ).waitIdle( ) );

    LTB_CHECK( presentation_.rebuild( gpu_, { .rebuild = rebuild } ) );

    // The image rays are traced into has to stay as big as the window.
    auto const extent        = presentation_.swapchain( ).settings( ).extent;
    auto const target_extent = target_.image.image( ).settings( ).extent;
    if ( ( extent.width != target_extent.width ) || ( extent.height != target_extent.height ) )
    {
        // Created before the old one is replaced, so a failure leaves the old one in use.
        LTB_CHECK( auto target, create_target( gpu_, extent ) );
        use_target( gpu_, ray_tracing_, display_, sampler_.get( ), target );
        target_ = std::move( target );
    }

    return utils::success( );
}

auto RayTracingApp::clean_up( ) -> utils::Result< void >
{
    VK_CHECK( gpu_.device( ).get( ).waitIdle( ) );

    return utils::success( );
}

auto RayTracingApp::render( ) -> utils::Result< void >
{
    LTB_CHECK(
        auto const swapchain_status,
        cmd_and_sync_.render_frame(
            presentation_.swapchain( ),
            { .submit_queue = graphics_queue_, .present_queue = present_queue_ },
            std::bind_front( &RayTracingApp::record_render_commands, this )
        )
    );

    if ( vlk::objs::SwapchainStatus::NeedsRebuild == swapchain_status )
    {
        return this->rebuild_presentation( vlk::objs::Rebuild::Always );
    }
    return utils::success( );
}

auto RayTracingApp::record_render_commands( vlk::objs::FrameInfo const& frame )
    -> utils::Result< void >
{
    auto const& commands = frame.command_buffer;
    auto const  image    = target_.image.image( ).get( );
    auto const  extent   = presentation_.swapchain( ).settings( ).extent;

    // Circles the scene, looking at a point a little above the floor.
    constexpr auto orbit_radius = 7.0F;
    constexpr auto eye_height   = 3.5F;
    constexpr auto look_at      = glm::vec3( 0.0F, 0.0F, 0.8F );
    constexpr auto vertical     = glm::vec3( 0.0F, 0.0F, 1.0F );
    constexpr auto fov_y        = glm::radians( 45.0F );

    auto const eye = glm::vec3(
        orbit_radius * std::cos( camera_angle_ ),
        orbit_radius * std::sin( camera_angle_ ),
        eye_height
    );
    auto const forward = glm::normalize( look_at - eye );
    auto const right   = glm::normalize( glm::cross( forward, vertical ) );
    auto const up      = glm::cross( right, forward );

    auto const half_height = std::tan( fov_y * 0.5F );
    auto const half_width  = half_height * static_cast< float32 >( extent.width )
                           / static_cast< float32 >( extent.height );

    auto const camera = Camera{
        .eye                = glm::vec4( eye, 1.0F ),
        .forward            = glm::vec4( forward, 0.0F ),
        .right              = glm::vec4( right * half_width, 0.0F ),
        .up                 = glm::vec4( up * half_height, 0.0F ),
        .direction_to_light = glm::vec4( glm::normalize( glm::vec3( 0.5F, -0.3F, 1.0F ) ), 0.0F ),
    };

    // The last frame may still be reading the image. Its old contents aren't needed,
    // which is also what lets the first frame use an image that has no layout yet.
    commands.pipelineBarrier(
        vk::PipelineStageFlagBits::eFragmentShader,
        vk::PipelineStageFlagBits::eRayTracingShaderKHR,
        { },
        { },
        { },
        target_barrier(
            image,
            vk::ImageLayout::eUndefined,
            vk::AccessFlagBits::eShaderRead,
            vk::AccessFlagBits::eShaderWrite
        )
    );

    ray_tracing_.bind( commands );
    commands.pushConstants(
        ray_tracing_.pipeline_layout( ).get( ),
        vk::ShaderStageFlagBits::eRaygenKHR,
        0U,
        sizeof( camera ),
        &camera
    );
    ray_tracing_.trace_rays( commands, extent );

    // The traced image has to be finished before it is drawn.
    commands.pipelineBarrier(
        vk::PipelineStageFlagBits::eRayTracingShaderKHR,
        vk::PipelineStageFlagBits::eFragmentShader,
        { },
        { },
        { },
        target_barrier(
            image,
            target_layout,
            vk::AccessFlagBits::eShaderWrite,
            vk::AccessFlagBits::eShaderRead
        )
    );

    // The render pass ends when `render_pass` goes out of scope.
    LTB_CHECK(
        auto const render_pass,
        presentation_.begin_render_pass( {
            .command_buffer = frame.command_buffer,
            .image_index    = frame.image_index,
        } )
    );

    display_.bind( commands );
    LTB_CHECK( display_.bind_descriptor_sets( frame ) );

    constexpr auto fullscreen_triangle_vertices = 3U;
    commands.draw( fullscreen_triangle_vertices, 1U, 0U, 0U );

    return utils::success( );
}

} // namespace ltb
