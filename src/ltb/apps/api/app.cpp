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
#include <glm/gtc/matrix_transform.hpp>
#include <spdlog/spdlog.h>

namespace ltb
{
namespace
{

using VertexPosition = glm::vec3;
using VertexColor    = glm::vec3;
using VertexIndex    = uint32;

constexpr auto vertex_positions = std::array{
    VertexPosition{ -0.5F, -0.5F, +0.0F },
    VertexPosition{ +0.5F, -0.5F, +0.0F },
    VertexPosition{ +0.5F, +0.5F, +0.0F },
    VertexPosition{ -0.5F, +0.5F, +0.0F },

    VertexPosition{ -0.5F, -0.5F, -0.5F },
    VertexPosition{ +0.5F, -0.5F, -0.5F },
    VertexPosition{ +0.5F, +0.5F, -0.5F },
    VertexPosition{ -0.5F, +0.5F, -0.5F },
};
constexpr auto vertex_positions_size = static_cast< uint32 >( sizeof( vertex_positions ) );

constexpr auto vertex_colors = std::array{
    VertexColor{ 1.0F, 0.0F, 0.0F },
    VertexColor{ 0.0F, 1.0F, 0.0F },
    VertexColor{ 0.0F, 0.0F, 1.0F },
    VertexColor{ 1.0F, 1.0F, 1.0F },

    VertexColor{ 1.0F, 0.0F, 0.0F },
    VertexColor{ 0.0F, 1.0F, 0.0F },
    VertexColor{ 0.0F, 0.0F, 1.0F },
    VertexColor{ 1.0F, 1.0F, 1.0F },
};
constexpr auto vertex_colors_size = static_cast< uint32 >( sizeof( vertex_colors ) );

constexpr auto indices = std::array{
    VertexIndex{ 0U },
    VertexIndex{ 1U },
    VertexIndex{ 2U },
    VertexIndex{ 2U },
    VertexIndex{ 3U },
    VertexIndex{ 0U },

    VertexIndex{ 4U },
    VertexIndex{ 5U },
    VertexIndex{ 6U },
    VertexIndex{ 6U },
    VertexIndex{ 7U },
    VertexIndex{ 4U },
};
constexpr auto index_buffer_size = static_cast< uint32 >( sizeof( indices ) );

struct CameraBufferObject
{
    glm::mat4 view_from_world = glm::identity< glm::mat4 >( );
    glm::mat4 clip_from_view  = glm::identity< glm::mat4 >( );
    glm::mat4 clip_from_world = glm::identity< glm::mat4 >( );
};

struct ModelBufferObject
{
    glm::mat4 transform = glm::identity< glm::mat4 >( );
};

struct BufferAndMemory
{
    vlk::Buffer       buffer;
    vlk::DeviceMemory memory;
};

/// \brief Creates a buffer and binds new memory to it.
auto create_buffer_and_memory(
    vlk::Device const&            device,
    vk::DeviceSize const          size,
    vk::BufferUsageFlags const    buffer_usage,
    vk::MemoryPropertyFlags const memory_properties
) -> utils::Result< BufferAndMemory >
{
    LTB_CHECK(
        auto buffer,
        vlk::Buffer::create( device, { .size = size, .usage = buffer_usage } )
    );

    auto const memory_requirements = buffer.memory_requirements( );
    LTB_CHECK(
        auto const memory_type_index,
        device.physical_device( )
            .find_memory_type_index( { memory_requirements }, memory_properties )
    );

    LTB_CHECK(
        auto memory,
        vlk::DeviceMemory::create(
            device,
            {
                .allocation_size   = memory_requirements.size,
                .memory_type_index = memory_type_index,
            }
        )
    );

    constexpr auto memory_offset = 0U;
    VK_CHECK( device.get( ).bindBufferMemory( buffer.get( ), memory.get( ), memory_offset ) );

    return BufferAndMemory{ std::move( buffer ), std::move( memory ) };
}

auto update_model_uniforms( utils::Duration const& duration_since_start )
{
    auto const& time_seconds = utils::to_seconds< float32 >( duration_since_start );

    auto const     rotation_angle = time_seconds * glm::radians( 90.0F );
    constexpr auto rotation_axis  = glm::vec3( 0.0F, 0.0F, 1.0F );

    return ModelBufferObject{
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

    return CameraBufferObject{
        .view_from_world = view_from_model,
        .clip_from_view  = clip_from_view,
        .clip_from_world = clip_from_view * view_from_model,
    };
}

} // namespace

ApiApp::ApiApp(
    VulkanSurfaceGpu          gpu,
    vlk::RenderPass           render_pass,
    Presentation              present,
    GraphicsPipeline          graphics,
    CommandAndSynchronization cmd_and_sync,
    CameraUniformBuffer       camera_uniform,
    VertexBufferObject        vbo
)
    : gpu_( std::move( gpu ) )
    , render_pass_( std::move( render_pass ) )
    , present_( std::move( present ) )
    , graphics_( std::move( graphics ) )
    , cmd_and_sync_( std::move( cmd_and_sync ) )
    , camera_uniform_( std::move( camera_uniform ) )
    , vbo_( std::move( vbo ) )
{
    timer_.start( );
}

auto ApiApp::create( window::Window const& window ) -> utils::Result< ApiApp >
{
    LTB_CHECK( auto gpu, create_gpu( window ) );

    LTB_CHECK( auto swapchain, create_swapchain( gpu, nullptr ) );
    LTB_CHECK(
        auto render_pass,
        vlk::RenderPass::create(
            gpu.device,
            {
                .color_attachment_format = swapchain.image_format( ),
                .depth_attachment_format = gpu.device.physical_device( ).depth_image_format( ),
            }
        )
    );
    LTB_CHECK( auto present, create_presentation( gpu, std::move( swapchain ), render_pass ) );

    LTB_CHECK( auto graphics, create_graphics( gpu, render_pass ) );
    LTB_CHECK(
        auto cmd_and_sync,
        create_command_and_sync( gpu, static_cast< uint32 >( present.swapchain.images( ).size( ) ) )
    );
    LTB_CHECK( auto camera_uniform, create_camera_buffers( gpu, graphics ) );
    LTB_CHECK( auto vbo, create_vertex_buffer( gpu, cmd_and_sync.command_pool ) );

    auto app = ApiApp{
        std::move( gpu ),
        std::move( render_pass ),
        std::move( present ),
        std::move( graphics ),
        std::move( cmd_and_sync ),
        std::move( camera_uniform ),
        std::move( vbo ),
    };
    LTB_CHECK( app.set_camera_buffers( ) );

    return app;
}

auto ApiApp::fixed_step_update( exec::UpdateLoopStatus const& status ) -> exec::UpdateRequests
{
    return status.requests;
}

auto ApiApp::frame_update( exec::UpdateLoopStatus const& status ) -> exec::UpdateRequests
{
    if ( auto result = this->render( ); !result )
    {
        spdlog::error( "ApiApp::render() failed: {}", result.error( ).debug_error_message( ) );

        // Stop instead of failing (and logging) every frame.
        auto requests             = status.requests;
        requests.exit_update_loop = true;
        return requests;
    }

    return status.requests;
}

auto ApiApp::on_resize( glm::ivec2 const size ) -> utils::Result< void >
{
    utils::ignore( size );
    return this->rebuild_swapchain( );
}

auto ApiApp::rebuild_swapchain( ) -> utils::Result< void >
{
    // A minimized window has no size. Keep the current swapchain until it has one again.
    auto const size = gpu_.surface.framebuffer_size( );
    if ( ( 0U == size.width ) || ( 0U == size.height ) )
    {
        return utils::success( );
    }

    // The old swapchain, its image views, the framebuffers, and the depth image are all
    // destroyed below, so the GPU must be done with them first.
    VK_CHECK( gpu_.device.get( ).waitIdle( ) );
    spdlog::debug( "rebuild_swapchain()" );

    LTB_CHECK( auto swapchain, create_swapchain( gpu_, &present_.swapchain ) );
    LTB_CHECK( auto present, create_presentation( gpu_, std::move( swapchain ), render_pass_ ) );

    // The old presentation is destroyed here, in reverse dependency order.
    auto const old_present = std::exchange( present_, std::move( present ) );
    utils::ignore( old_present );

    return this->set_camera_buffers( );
}

auto ApiApp::clean_up( ) -> utils::Result< void >
{
    VK_CHECK( gpu_.device.get( ).waitIdle( ) );

    return utils::success( );
}

auto ApiApp::create_gpu( window::Window const& window ) -> utils::Result< VulkanSurfaceGpu >
{
    LTB_CHECK( auto instance, vlk::Instance::create( { }, &window ) );
    LTB_CHECK( auto surface, vlk::Surface::create( instance, window ) );
    LTB_CHECK( auto physical_device, vlk::PhysicalDevice::create( instance, &surface, { } ) );
    LTB_CHECK( auto device, vlk::Device::create( std::move( physical_device ) ) );

    LTB_CHECK_VALID( device.queues( ).contains( vlk::QueueType::Graphics ) );
    LTB_CHECK_VALID( device.queues( ).contains( vlk::QueueType::Surface ) );
    auto const graphics_queue = device.queues( ).at( vlk::QueueType::Graphics );
    auto const present_queue  = device.queues( ).at( vlk::QueueType::Surface );

    LTB_CHECK( auto descriptor_pool, vlk::DescriptorPool::create( device, { } ) );

    return VulkanSurfaceGpu{
        std::move( instance ),
        std::move( surface ),
        std::move( device ),
        graphics_queue,
        present_queue,
        std::move( descriptor_pool ),
    };
}

auto ApiApp::create_swapchain( VulkanSurfaceGpu const& gpu, vlk::Swapchain const* const old )
    -> utils::Result< vlk::Swapchain >
{
    return vlk::Swapchain::
        create( gpu.device, gpu.surface, { .extent = gpu.surface.framebuffer_size( ) }, old );
}

auto ApiApp::create_presentation(
    VulkanSurfaceGpu const& gpu,
    vlk::Swapchain          swapchain,
    vlk::RenderPass const&  render_pass
) -> utils::Result< Presentation >
{
    // The swapchain clamps the requested extent to what the surface supports. Every
    // framebuffer attachment (including the depth image) must use that clamped extent.
    auto const swapchain_extent = swapchain.settings( ).extent;

    auto swapchain_image_views = std::vector< vlk::ImageView >{ };
    swapchain_image_views.reserve( swapchain.images( ).size( ) );
    for ( auto const& image : swapchain.images( ) )
    {
        LTB_CHECK(
            auto image_view,
            vlk::ImageView::
                create( gpu.device, { .image = image, .format = swapchain.image_format( ) } )
        );
        swapchain_image_views.push_back( std::move( image_view ) );
    }

    auto const depth_format = render_pass.settings( ).depth_attachment_format;
    LTB_CHECK(
        auto depth_image,
        vlk::Image::create(
            gpu.device,
            {
                .extent = { swapchain_extent.width, swapchain_extent.height, 1 },
                .format = depth_format,
                .usage  = vk::ImageUsageFlagBits::eDepthStencilAttachment,
            }
        )
    );

    auto const& depth_memory_requirements = depth_image.memory_requirements( );
    LTB_CHECK(
        auto const depth_memory_type_index,
        gpu.device.physical_device( ).find_memory_type_index(
            { depth_memory_requirements },
            vk::MemoryPropertyFlagBits::eDeviceLocal
        )
    );
    LTB_CHECK(
        auto depth_image_memory,
        vlk::DeviceMemory::create(
            gpu.device,
            {
                .allocation_size   = depth_memory_requirements.size,
                .memory_type_index = depth_memory_type_index,
            }
        )
    );

    constexpr auto memory_offset = 0U;
    VK_CHECK(
        gpu.device.get( )
            .bindImageMemory( depth_image.get( ), depth_image_memory.get( ), memory_offset )
    );

    LTB_CHECK(
        auto depth_image_view,
        vlk::ImageView::create(
            gpu.device,
            {
                .image       = depth_image.get( ),
                .format      = depth_format,
                .aspect_mask = vk::ImageAspectFlagBits::eDepth,
            }
        )
    );

    auto framebuffers = std::vector< vlk::Framebuffer >{ };
    framebuffers.reserve( swapchain_image_views.size( ) );
    for ( auto const& image_view : swapchain_image_views )
    {
        LTB_CHECK(
            auto framebuffer,
            vlk::Framebuffer::create(
                gpu.device,
                render_pass,
                {
                    .attachments = { image_view.get( ), depth_image_view.get( ) },
                    .extent      = swapchain_extent,
                    .layers      = 1U,
                }
            )
        );
        framebuffers.push_back( std::move( framebuffer ) );
    }

    return Presentation{
        std::move( swapchain ),
        std::move( swapchain_image_views ),
        std::move( depth_image ),
        std::move( depth_image_memory ),
        std::move( depth_image_view ),
        std::move( framebuffers ),
    };
}

auto ApiApp::create_graphics( VulkanSurfaceGpu const& gpu, vlk::RenderPass const& render_pass )
    -> utils::Result< GraphicsPipeline >
{
    auto shader_modules = std::vector< vlk::ShaderModule >{ };
    LTB_CHECK(
        auto vertex_shader,
        vlk::ShaderModule::create(
            gpu.device,
            {
                .spirv_file = vlk::config::spirv_dir_path( ) / "tutorial.vert.spv",
                .stage      = vk::ShaderStageFlagBits::eVertex,
            }
        )
    );
    LTB_CHECK(
        auto fragment_shader,
        vlk::ShaderModule::create(
            gpu.device,
            {
                .spirv_file = vlk::config::spirv_dir_path( ) / "tutorial.frag.spv",
                .stage      = vk::ShaderStageFlagBits::eFragment,
            }
        )
    );
    shader_modules.push_back( std::move( vertex_shader ) );
    shader_modules.push_back( std::move( fragment_shader ) );

    LTB_CHECK(
        auto descriptor_set_layout,
        vlk::DescriptorSetLayout::create(
            gpu.device,
            {
                .bindings = {
                    vk::DescriptorSetLayoutBinding{ }
                        .setBinding( 0U )
                        .setDescriptorType( vk::DescriptorType::eUniformBuffer )
                        .setDescriptorCount( 1U )
                        .setStageFlags( vk::ShaderStageFlagBits::eVertex ),
                },
            }
        )
    );

    LTB_CHECK(
        auto descriptor_sets,
        vlk::DescriptorSets::create(
            gpu.device,
            gpu.descriptor_pool,
            { .layouts = { exec::max_frames_in_flight, descriptor_set_layout.get( ) } }
        )
    );

    LTB_CHECK(
        auto pipeline_layout,
        vlk::PipelineLayout::create(
            gpu.device,
            {
                .descriptor_set_layouts = { descriptor_set_layout.get( ) },
                .push_constant_ranges   = {
                    vk::PushConstantRange{ }
                        .setStageFlags( vk::ShaderStageFlagBits::eVertex )
                        .setOffset( 0U )
                        .setSize( sizeof( ModelBufferObject ) ),
                },
            }
        )
    );

    static_assert( std::is_same_v< VertexPosition, glm::vec3 > );
    constexpr auto position_size   = sizeof( VertexPosition );
    constexpr auto position_format = vk::Format::eR32G32B32Sfloat;

    static_assert( std::is_same_v< VertexColor, glm::vec3 > );
    constexpr auto color_size   = sizeof( VertexColor );
    constexpr auto color_format = vk::Format::eR32G32B32Sfloat;

    auto vertex_bindings = std::vector{
        vk::VertexInputBindingDescription{ }
            .setBinding( 0U )
            .setStride( position_size )
            .setInputRate( vk::VertexInputRate::eVertex ),
        vk::VertexInputBindingDescription{ }
            .setBinding( 1U )
            .setStride( color_size )
            .setInputRate( vk::VertexInputRate::eVertex ),
    };

    auto vertex_attributes = std::vector{
        vk::VertexInputAttributeDescription{ }
            .setBinding( 0U )
            .setLocation( 0U )
            .setFormat( position_format )
            .setOffset( 0U ),
        vk::VertexInputAttributeDescription{ }
            .setBinding( 1U )
            .setLocation( 1U )
            .setFormat( color_format )
            .setOffset( 0U ),
    };

    LTB_CHECK(
        auto pipeline,
        vlk::GraphicsPipeline::create(
            gpu.device,
            render_pass,
            shader_modules,
            pipeline_layout,
            {
                .vertex_bindings   = std::move( vertex_bindings ),
                .vertex_attributes = std::move( vertex_attributes ),
            }
        )
    );

    return GraphicsPipeline{
        std::move( shader_modules ),
        std::move( descriptor_set_layout ),
        std::move( descriptor_sets ),
        std::move( pipeline_layout ),
        std::move( pipeline ),
    };
}

auto ApiApp::create_command_and_sync( VulkanSurfaceGpu const& gpu, uint32 const image_count )
    -> utils::Result< CommandAndSynchronization >
{
    LTB_CHECK(
        auto command_pool,
        vlk::CommandPool::create( gpu.device, { .queue_type = vlk::QueueType::Graphics } )
    );

    auto command_buffers            = std::vector< vlk::CommandBuffer >{ };
    auto in_flight_fences           = std::vector< vlk::Fence >{ };
    auto image_available_semaphores = std::vector< vlk::Semaphore >{ };

    for ( auto frame_index = 0U; frame_index < exec::max_frames_in_flight; ++frame_index )
    {
        LTB_CHECK( auto command_buffer, vlk::CommandBuffer::create( gpu.device, command_pool ) );
        LTB_CHECK( auto fence, vlk::Fence::create( gpu.device ) );
        LTB_CHECK( auto semaphore, vlk::Semaphore::create( gpu.device ) );

        command_buffers.push_back( std::move( command_buffer ) );
        in_flight_fences.push_back( std::move( fence ) );
        image_available_semaphores.push_back( std::move( semaphore ) );
    }

    auto render_finished_semaphores = std::vector< vlk::Semaphore >{ };
    for ( auto image_index = 0U; image_index < image_count; ++image_index )
    {
        LTB_CHECK( auto semaphore, vlk::Semaphore::create( gpu.device ) );
        render_finished_semaphores.push_back( std::move( semaphore ) );
    }

    return CommandAndSynchronization{
        std::move( command_pool ),
        std::move( command_buffers ),
        std::move( in_flight_fences ),
        std::move( image_available_semaphores ),
        std::move( render_finished_semaphores ),
    };
}

auto ApiApp::create_camera_buffers( VulkanSurfaceGpu const& gpu, GraphicsPipeline const& graphics )
    -> utils::Result< CameraUniformBuffer >
{
    // Each frame's camera data is bound with its own descriptor offset, which must be a
    // multiple of the device's minimum uniform buffer offset alignment.
    auto const ubo_alignment
        = gpu.device.physical_device( ).properties( ).limits.minUniformBufferOffsetAlignment;

    auto layout = vlk::MemoryLayout{ };
    vlk::append_memory_size_n(
        layout,
        { sizeof( CameraBufferObject ), ubo_alignment },
        exec::max_frames_in_flight
    );

    LTB_CHECK(
        auto buffer_and_memory,
        create_buffer_and_memory(
            gpu.device,
            layout.total_size,
            vk::BufferUsageFlagBits::eUniformBuffer,
            vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent
        )
    );
    auto& [ buffer, memory ] = buffer_and_memory;

    LTB_CHECK( auto* const mapped_data, memory.map( ) );

    auto const& descriptor_sets = graphics.descriptor_sets.get( );

    for ( auto frame_index = 0U; frame_index < exec::max_frames_in_flight; ++frame_index )
    {
        LTB_CHECK_VALID( frame_index < layout.ranges.size( ) );
        LTB_CHECK_VALID( frame_index < descriptor_sets.size( ) );

        auto const& memory_range   = layout.ranges[ frame_index ];
        auto const& descriptor_set = descriptor_sets[ frame_index ];

        auto const descriptor_buffer_info = vk::DescriptorBufferInfo{ }
                                                .setBuffer( buffer.get( ) )
                                                .setOffset( memory_range.offset )
                                                .setRange( memory_range.size );

        auto const descriptor_writes = std::vector{
            vk::WriteDescriptorSet{ }
                .setDstSet( descriptor_set )
                .setDstBinding( 0U )
                .setDstArrayElement( 0U )
                .setDescriptorType( vk::DescriptorType::eUniformBuffer )
                .setBufferInfo( descriptor_buffer_info ),
        };
        gpu.device.get( ).updateDescriptorSets( descriptor_writes, { } );
    }

    return CameraUniformBuffer{
        std::move( layout ),
        std::move( buffer ),
        std::move( memory ),
        mapped_data,
    };
}

auto ApiApp::set_camera_buffers( ) -> utils::Result< void >
{
    auto const ubo = update_camera_uniforms( present_.swapchain.settings( ).extent );

    for ( auto const& memory_range : camera_uniform_.layout.ranges )
    {
        auto* dst_data = camera_uniform_.mapped_data + memory_range.offset;
        LTB_CHECK_VALID( memory_range.size >= sizeof( ubo ) );
        LTB_CHECK_VALID( std::memcpy( dst_data, &ubo, sizeof( ubo ) ) == dst_data );
    }

    return utils::success( );
}

auto ApiApp::create_vertex_buffer(
    VulkanSurfaceGpu const& gpu,
    vlk::CommandPool const& command_pool
) -> utils::Result< VertexBufferObject >
{
    auto const position_range = vlk::MemoryRange{
        .size   = vertex_positions_size,
        .offset = 0U,
    };
    auto const color_range = vlk::MemoryRange{
        .size   = vertex_colors_size,
        .offset = position_range.size,
    };
    auto const index_range = vlk::MemoryRange{
        .size   = index_buffer_size,
        .offset = position_range.size + color_range.size,
    };

    auto const total_buffer_size = position_range.size + color_range.size + index_range.size;

    LTB_CHECK(
        auto vertex,
        create_buffer_and_memory(
            gpu.device,
            total_buffer_size,
            vk::BufferUsageFlagBits::eVertexBuffer | vk::BufferUsageFlagBits::eIndexBuffer
                | vk::BufferUsageFlagBits::eTransferDst,
            vk::MemoryPropertyFlagBits::eDeviceLocal
        )
    );
    LTB_CHECK_VALID( total_buffer_size <= vertex.memory.size( ) );

    LTB_CHECK(
        auto staging,
        create_buffer_and_memory(
            gpu.device,
            total_buffer_size,
            vk::BufferUsageFlagBits::eTransferSrc,
            vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent
        )
    );
    LTB_CHECK_VALID( total_buffer_size <= staging.memory.size( ) );

    LTB_CHECK( auto* const data, staging.memory.map( ) );

    constexpr auto host_data = std::array< void const*, 3U >{
        vertex_positions.data( ),
        vertex_colors.data( ),
        indices.data( ),
    };
    auto const host_ranges = std::array{ position_range, color_range, index_range };

    for ( auto i = 0UZ; i < 3UZ; ++i )
    {
        auto const* src_data = host_data.at( i );
        auto const& range    = host_ranges.at( i );
        auto*       dst_data = data + range.offset;
        LTB_CHECK_VALID( std::memcpy( dst_data, src_data, range.size ) == dst_data );
    }
    staging.memory.unmap( );

    // Copy from staging buffer to vertex buffer
    LTB_CHECK(
        vlk::copy_buffer(
            gpu.device,
            command_pool,
            gpu.graphics_queue,
            staging.buffer,
            vertex.buffer,
            { vk::BufferCopy{ }.setSize( total_buffer_size ) }
        )
    );

    return VertexBufferObject{
        position_range,
        color_range,
        index_range,
        std::move( vertex.buffer ),
        std::move( vertex.memory ),
    };
}

auto ApiApp::render( ) -> utils::Result< void >
{
    constexpr auto max_possible_timeout = std::numeric_limits< uint64 >::max( );

    auto const& command_buffer
        = cmd_and_sync_.command_buffers[ cmd_and_sync_.current_frame_index ].get( );
    auto const& in_flight_fence
        = cmd_and_sync_.in_flight_fences[ cmd_and_sync_.current_frame_index ].get( );
    auto const& image_available_semaphore
        = cmd_and_sync_.image_available_semaphores[ cmd_and_sync_.current_frame_index ].get( );

    auto const     fences       = std::array{ in_flight_fence };
    constexpr auto wait_for_all = true;
    VK_CHECK( gpu_.device.get( ).waitForFences( fences, wait_for_all, max_possible_timeout ) );

    auto const image_index_result = gpu_.device.get( ).acquireNextImageKHR(
        present_.swapchain.get( ),
        max_possible_timeout,
        image_available_semaphore
    );
    if ( image_index_result.result == vk::Result::eErrorOutOfDateKHR )
    {
        // No image was acquired (so the semaphore won't be signaled). Recreate the swapchain
        // and try again next frame.
        return this->rebuild_swapchain( );
    }
    if ( image_index_result.result != vk::Result::eSuboptimalKHR
         && image_index_result.result != vk::Result::eSuccess )
    {
        return LTB_MAKE_UNEXPECTED_ERROR(
            "acquireNextImageKHR failed: {}",
            vk::to_string( image_index_result.result )
        );
    }
    // Suboptimal is a success code: the image is acquired, so keep rendering. Presenting
    // will report suboptimal too, and the swapchain is rebuilt then.
    auto const image_index = image_index_result.value;

    constexpr auto reset_flags = vk::CommandBufferResetFlags{ };
    VK_CHECK( command_buffer.reset( reset_flags ) );

    LTB_CHECK( this->record_render_commands( {
        .command_buffer = command_buffer,
        .image_index    = image_index,
        .frame_index    = cmd_and_sync_.current_frame_index,
    } ) );

    // One semaphore per swapchain image. A rebuilt swapchain can have more images.
    while ( cmd_and_sync_.render_finished_semaphores.size( ) <= image_index )
    {
        LTB_CHECK( auto semaphore, vlk::Semaphore::create( gpu_.device ) );
        cmd_and_sync_.render_finished_semaphores.push_back( std::move( semaphore ) );
    }
    auto const& render_finished_semaphore
        = cmd_and_sync_.render_finished_semaphores[ image_index ].get( );

    auto const     wait_semaphores = std::array{ image_available_semaphore };
    constexpr auto wait_stages     = std::array< vk::PipelineStageFlags, 1U >{
        vk::PipelineStageFlagBits::eColorAttachmentOutput
    };
    auto const signal_semaphores = std::array{ render_finished_semaphore };

    auto const submit_info = vk::SubmitInfo{ }
                                 .setWaitSemaphores( wait_semaphores )
                                 .setWaitDstStageMask( wait_stages )
                                 .setCommandBuffers( command_buffer )
                                 .setSignalSemaphores( signal_semaphores );

    // Reset right before submitting so an earlier error can't leave the fence unsignaled
    // (which would make the next wait on it hang forever).
    VK_CHECK( gpu_.device.get( ).resetFences( fences ) );
    VK_CHECK( gpu_.graphics_queue.submit( submit_info, in_flight_fence ) );

    auto const present_info = vk::PresentInfoKHR{ }
                                  .setWaitSemaphores( signal_semaphores )
                                  .setSwapchains( present_.swapchain.get( ) )
                                  .setImageIndices( image_index );

    auto const present_result = gpu_.present_queue.presentKHR( present_info );

    // This frame slot's work is submitted whether or not presenting succeeds.
    cmd_and_sync_.current_frame_index
        = ( cmd_and_sync_.current_frame_index + 1U ) % exec::max_frames_in_flight;

    switch ( present_result )
    {
        using enum vk::Result;
        case eErrorOutOfDateKHR:
        case eSuboptimalKHR:
            // The swapchain no longer matches the surface. Not a real error.
            return this->rebuild_swapchain( );
        default:
            VK_CHECK( present_result );
            break;
    }

    return utils::success( );
}

auto ApiApp::record_render_commands( FrameInfo const& frame ) -> utils::Result< void >
{
    VK_CHECK( frame.command_buffer.begin( vk::CommandBufferBeginInfo{ } ) );

    LTB_CHECK_VALID( frame.image_index < present_.framebuffers.size( ) );
    auto& framebuffer = present_.framebuffers[ frame.image_index ];

    auto const extent = present_.swapchain.settings( ).extent;

    auto const clear_values = std::array{
        vk::ClearValue{ }.setColor( { 0.35F, 0.35F, 0.35F, 1.0F } ),
        vk::ClearValue{ }.setDepthStencil( { 1.0F, 0U } ),
    };
    auto const render_pass_info
        = vk::RenderPassBeginInfo{ }
              .setRenderPass( render_pass_.get( ) )
              .setFramebuffer( framebuffer.get( ) )
              .setRenderArea( vk::Rect2D{ }.setOffset( { 0, 0 } ).setExtent( extent ) )
              .setClearValues( clear_values );

    frame.command_buffer.beginRenderPass( render_pass_info, vk::SubpassContents::eInline );

    auto const viewports = std::vector{
        vk::Viewport{ }
            .setX( 0.0F )
            .setY( 0.0F )
            .setWidth( static_cast< float32 >( extent.width ) )
            .setHeight( static_cast< float32 >( extent.height ) )
            .setMinDepth( 0.0F )
            .setMaxDepth( 1.0F ),
    };
    constexpr auto first_viewport_index = 0UL;
    frame.command_buffer.setViewport( first_viewport_index, viewports );

    auto const scissors = std::vector{
        vk::Rect2D{ }.setOffset( { 0, 0 } ).setExtent( present_.swapchain.settings( ).extent ),
    };
    constexpr auto first_scissor_index = 0UL;
    frame.command_buffer.setScissor( first_scissor_index, scissors );

    frame.command_buffer
        .bindPipeline( vk::PipelineBindPoint::eGraphics, graphics_.pipeline.get( ) );

    auto const descriptor_sets = graphics_.descriptor_sets.get( );
    LTB_CHECK_VALID( frame.frame_index < descriptor_sets.size( ) );

    constexpr auto bind_point = vk::PipelineBindPoint::eGraphics;
    constexpr auto first_set  = 0U;
    frame.command_buffer.bindDescriptorSets(
        bind_point,
        graphics_.pipeline_layout.get( ),
        first_set,
        descriptor_sets[ frame.frame_index ],
        { }
    );

    auto const model_uniform = update_model_uniforms( timer_.duration_since_start( ) );

    constexpr auto model_offset = 0U;
    frame.command_buffer.pushConstants(
        graphics_.pipeline_layout.get( ),
        vk::ShaderStageFlagBits::eVertex,
        model_offset,
        sizeof( model_uniform ),
        &model_uniform
    );

    constexpr auto first_binding  = 0U;
    auto const     vertex_buffers = std::array{
        vbo_.buffer.get( ),
        vbo_.buffer.get( ),
    };
    auto const vertex_offsets = std::array{
        vbo_.position_range.offset,
        vbo_.color_range.offset,
    };
    frame.command_buffer.bindVertexBuffers( first_binding, vertex_buffers, vertex_offsets );

    static_assert( std::is_same_v< VertexIndex, uint32 > );
    constexpr auto index_type = vk::IndexType::eUint32;

    auto const index_offset = vbo_.index_range.offset;
    auto const index_buffer = vbo_.buffer.get( );
    frame.command_buffer.bindIndexBuffer( index_buffer, index_offset, index_type );

    constexpr auto index_count    = static_cast< uint32 >( indices.size( ) );
    constexpr auto instance_count = 1U;
    constexpr auto first_index    = 0U;
    constexpr auto vertex_offset  = 0;
    constexpr auto first_instance = 0U;
    frame.command_buffer
        .drawIndexed( index_count, instance_count, first_index, vertex_offset, first_instance );

    frame.command_buffer.endRenderPass( );

    VK_CHECK( frame.command_buffer.end( ) );

    return utils::success( );
}

} // namespace ltb
