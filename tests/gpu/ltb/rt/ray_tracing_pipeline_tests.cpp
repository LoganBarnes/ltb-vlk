// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/rt/ray_tracing_pipeline.hpp"

// project
#include "ltb/rt/ray_tracing_gpu_fixture.hpp"
#include "ltb/vlk/image_view.hpp"
#include "ltb/vlk/objs/vulkan_image.hpp"

// external
#include <glm/gtc/matrix_transform.hpp>

// standard
#include <array>
#include <cstring>

namespace ltb::vlk
{
namespace
{

constexpr auto image_format = vk::Format::eR8G8B8A8Unorm;
constexpr auto image_extent = vk::Extent2D{ 16U, 16U };

using Pixel = std::array< uint8, 4U >;

constexpr auto hit_red   = uint8{ 255U };
constexpr auto miss_blue = Pixel{ 0U, 0U, 255U, 255U };

/// \brief A pipeline of the `hit_or_miss` shaders: a scene and an image to trace it into.
auto hit_or_miss_settings( ) -> RayTracingPipelineSettings
{
    return {
        .ray_generation   = { .spirv_file = test_spirv_file( "hit_or_miss.rgen" ) },
        .miss             = { { .spirv_file = test_spirv_file( "hit_or_miss.rmiss" ) } },
        .closest_hit      = { { .spirv_file = test_spirv_file( "hit_or_miss.rchit" ) } },
        .uniform_bindings = {
            vk::DescriptorSetLayoutBinding{ }
                .setBinding( 0U )
                .setDescriptorType( vk::DescriptorType::eAccelerationStructureKHR )
                .setDescriptorCount( 1U )
                .setStageFlags( vk::ShaderStageFlagBits::eRaygenKHR ),
            vk::DescriptorSetLayoutBinding{ }
                .setBinding( 1U )
                .setDescriptorType( vk::DescriptorType::eStorageImage )
                .setDescriptorCount( 1U )
                .setStageFlags( vk::ShaderStageFlagBits::eRaygenKHR ),
        },
    };
}

auto whole_image_barrier(
    vk::Image const       image,
    vk::ImageLayout const old_layout,
    vk::ImageLayout const new_layout,
    vk::AccessFlags const src_access,
    vk::AccessFlags const dst_access
) -> vk::ImageMemoryBarrier
{
    return vk::ImageMemoryBarrier{ }
        .setSrcAccessMask( src_access )
        .setDstAccessMask( dst_access )
        .setOldLayout( old_layout )
        .setNewLayout( new_layout )
        .setSrcQueueFamilyIndex( vk::QueueFamilyIgnored )
        .setDstQueueFamilyIndex( vk::QueueFamilyIgnored )
        .setImage( image )
        .setSubresourceRange( { vk::ImageAspectFlagBits::eColor, 0U, 1U, 0U, 1U } );
}

/// \brief Traces rays into `image`, then copies it to `pixel_buffer`.
struct TraceAndReadBack
{
    RayTracingPipeline const& pipeline;
    vk::Image                 image;
    vk::Buffer                pixel_buffer;

    auto operator( )( vk::CommandBuffer const& commands ) const -> utils::Result< void >
    {
        using enum vk::PipelineStageFlagBits;

        commands.pipelineBarrier(
            eTopOfPipe,
            eRayTracingShaderKHR,
            { },
            { },
            { },
            whole_image_barrier(
                image,
                vk::ImageLayout::eUndefined,
                vk::ImageLayout::eGeneral,
                { },
                vk::AccessFlagBits::eShaderWrite
            )
        );

        pipeline.bind( commands );
        pipeline.trace_rays( commands, image_extent );

        commands.pipelineBarrier(
            eRayTracingShaderKHR,
            eTransfer,
            { },
            { },
            { },
            whole_image_barrier(
                image,
                vk::ImageLayout::eGeneral,
                vk::ImageLayout::eTransferSrcOptimal,
                vk::AccessFlagBits::eShaderWrite,
                vk::AccessFlagBits::eTransferRead
            )
        );
        commands.copyImageToBuffer(
            image,
            vk::ImageLayout::eTransferSrcOptimal,
            pixel_buffer,
            vk::BufferImageCopy{ }
                .setImageSubresource( { vk::ImageAspectFlagBits::eColor, 0U, 0U, 1U } )
                .setImageExtent( { image_extent.width, image_extent.height, 1U } )
        );
        record_host_read_barrier( commands, eTransfer, vk::AccessFlagBits::eTransferWrite );

        return utils::success( );
    }
};

auto pixel_at( objs::VulkanBuffer const& pixel_buffer, uint32 const x, uint32 const y ) -> Pixel
{
    auto pixel = Pixel{ };
    std::memcpy(
        pixel.data( ),
        pixel_buffer.mapped_data( ) + ( ( y * image_extent.width + x ) * sizeof( Pixel ) ),
        sizeof( Pixel )
    );
    return pixel;
}

using RayTracingPipelineTest = RayTracingGpuTest;

TEST_F( RayTracingPipelineTest, TracesRaysIntoAnImage )
{
    auto const mesh = create_triangle_mesh( gpu( ) );
    ASSERT_TRUE( mesh.has_value( ) ) << mesh.error( ).error_message( );

    auto const bottom_level = AccelerationStructure::create_bottom_level(
        gpu( ),
        functions( ),
        command_pool( ),
        queue( ),
        mesh->geometry( gpu( ) )
    );
    ASSERT_TRUE( bottom_level.has_value( ) ) << bottom_level.error( ).error_message( );

    // The triangle is moved half the image's width to the right, so where it is hit shows
    // that the instance's transform is used.
    constexpr auto custom_index = 128U;
    auto const     world_from_object
        = glm::translate( glm::identity< glm::mat4 >( ), glm::vec3( 0.5F, 0.0F, 0.0F ) );

    auto const top_level = AccelerationStructure::create_top_level(
        gpu( ),
        functions( ),
        command_pool( ),
        queue( ),
        { make_instance( bottom_level.value( ), world_from_object, custom_index ) }
    );
    ASSERT_TRUE( top_level.has_value( ) ) << top_level.error( ).error_message( );

    auto const pipeline
        = RayTracingPipeline::create( gpu( ), functions( ), hit_or_miss_settings( ) );
    ASSERT_TRUE( pipeline.has_value( ) ) << pipeline.error( ).error_message( );

    auto const image = objs::VulkanImage::create(
        gpu( ),
        {
            .image = {
                .extent = { image_extent.width, image_extent.height, 1U },
                .format = image_format,
                .usage  = vk::ImageUsageFlagBits::eStorage | vk::ImageUsageFlagBits::eTransferSrc,
            },
        }
    );
    ASSERT_TRUE( image.has_value( ) ) << image.error( ).error_message( );

    auto const image_view = ImageView::
        create( gpu( ).device( ), { .image = image->image( ).get( ), .format = image_format } );
    ASSERT_TRUE( image_view.has_value( ) ) << image_view.error( ).error_message( );

    auto const pixel_buffer = create_mapped_buffer(
        gpu( ),
        image_extent.width * image_extent.height * sizeof( Pixel ),
        vk::BufferUsageFlagBits::eTransferDst
    );
    ASSERT_TRUE( pixel_buffer.has_value( ) ) << pixel_buffer.error( ).error_message( );

    auto const scene_info
        = vk::WriteDescriptorSetAccelerationStructureKHR{ }.setAccelerationStructures(
            top_level->get( )
        );
    auto const image_info = vk::DescriptorImageInfo{ }
                                .setImageView( image_view->get( ) )
                                .setImageLayout( vk::ImageLayout::eGeneral );
    gpu( ).device( ).get( ).updateDescriptorSets(
        {
            vk::WriteDescriptorSet{ }
                .setDstSet( pipeline->descriptor_set( ) )
                .setDstBinding( 0U )
                .setDescriptorType( vk::DescriptorType::eAccelerationStructureKHR )
                .setDescriptorCount( 1U )
                .setPNext( &scene_info ),
            vk::WriteDescriptorSet{ }
                .setDstSet( pipeline->descriptor_set( ) )
                .setDstBinding( 1U )
                .setDescriptorType( vk::DescriptorType::eStorageImage )
                .setImageInfo( image_info ),
        },
        { }
    );

    auto const ran = run_commands(
        gpu( ),
        TraceAndReadBack{
            pipeline.value( ),
            image->image( ).get( ),
            pixel_buffer->buffer( ).get( ),
        }
    );
    ASSERT_TRUE( ran.has_value( ) ) << ran.error( ).error_message( );

    constexpr auto middle_row = image_extent.height / 2U;

    // Three quarters of the way across, where the triangle was moved to.
    auto const hit
        = pixel_at( pixel_buffer.value( ), ( image_extent.width * 3U ) / 4U, middle_row );
    EXPECT_EQ( hit, ( Pixel{ hit_red, custom_index, 0U, 255U } ) );

    // The middle, where the triangle would be if it hadn't been moved.
    EXPECT_EQ( pixel_at( pixel_buffer.value( ), image_extent.width / 2U, middle_row ), miss_blue );

    // A corner, which the triangle is nowhere near.
    EXPECT_EQ( pixel_at( pixel_buffer.value( ), 0U, 0U ), miss_blue );
}

TEST_F( RayTracingPipelineTest, NeedsAMissShader )
{
    auto settings = hit_or_miss_settings( );
    settings.miss.clear( );

    EXPECT_FALSE(
        RayTracingPipeline::create( gpu( ), functions( ), std::move( settings ) ).has_value( )
    );
}

TEST_F( RayTracingPipelineTest, NeedsAClosestHitShader )
{
    auto settings = hit_or_miss_settings( );
    settings.closest_hit.clear( );

    EXPECT_FALSE(
        RayTracingPipeline::create( gpu( ), functions( ), std::move( settings ) ).has_value( )
    );
}

TEST_F( RayTracingPipelineTest, ReportsAShaderThatCannotBeLoaded )
{
    auto settings                      = hit_or_miss_settings( );
    settings.ray_generation.spirv_file = test_spirv_file( "no_such_shader.rgen" );

    EXPECT_FALSE(
        RayTracingPipeline::create( gpu( ), functions( ), std::move( settings ) ).has_value( )
    );
}

} // namespace
} // namespace ltb::vlk
