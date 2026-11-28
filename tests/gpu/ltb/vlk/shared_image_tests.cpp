// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/shared_image.hpp"

#if defined( LTB_IPC_SUPPORTED )

// project
#include "ltb/vlk/buffer.hpp"
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/command_buffer.hpp"
#include "ltb/vlk/command_pool.hpp"
#include "ltb/vlk/headless_gpu_fixture.hpp"
#include "ltb/vlk/objs/vulkan_gpu.hpp"

// external
#include <gtest/gtest.h>

// standard
#include <array>
#include <cstdlib>
#include <functional>
#include <optional>
#include <string_view>

namespace ltb::vlk
{
namespace
{

constexpr auto image_settings = SharedImageSettings{
    .extent = { 4U, 4U },
    .format = vk::Format::eR8G8B8A8Unorm,
    .usage  = vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eTransferSrc,
};

auto color_range( ) -> vk::ImageSubresourceRange
{
    return vk::ImageSubresourceRange{ }
        .setAspectMask( vk::ImageAspectFlagBits::eColor )
        .setLevelCount( 1U )
        .setLayerCount( 1U );
}

auto graphics_family( objs::VulkanGpu const& gpu ) -> uint32
{
    return gpu.physical_device( ).queue_families( ).at( QueueType::Graphics );
}

auto submit_and_wait(
    objs::VulkanGpu const&                            gpu,
    std::function< void( vk::CommandBuffer const& ) > record
) -> utils::Result< void >
{
    LTB_CHECK( auto const pool, CommandPool::create( gpu.device( ) ) );
    LTB_CHECK( auto const command_buffer, CommandBuffer::create( gpu.device( ), pool ) );
    auto const& commands = command_buffer.get( );

    VK_CHECK( commands.begin( vk::CommandBufferBeginInfo{ } ) );
    record( commands );
    VK_CHECK( commands.end( ) );

    auto const queue = gpu.device( ).queues( ).at( QueueType::Graphics );
    VK_CHECK( queue.submit( vk::SubmitInfo{ }.setCommandBuffers( commands ) ) );
    VK_CHECK( queue.waitIdle( ) );
    return utils::success( );
}

/// \brief Two devices stand in for two processes.
class SharedImageTest : public ::testing::Test
{
protected:
    void SetUp( ) override
    {
        auto const settings = objs::VulkanGpuSettings{
            .device = { .extensions = shared_image_device_extensions( ) },
        };
        auto exporter = objs::VulkanGpu::create( settings );
        auto importer = objs::VulkanGpu::create( settings );
        if ( !exporter || !importer )
        {
            auto const& error = ( !exporter ) ? exporter.error( ) : importer.error( );
            if ( gpu_is_required( ) )
            {
                FAIL( ) << "No device that can share images: " << error.error_message( );
            }
            GTEST_SKIP( ) << "No device that can share images: " << error.error_message( );
        }
        exporter_.emplace( std::move( exporter.value( ) ) );
        importer_.emplace( std::move( importer.value( ) ) );
    }

    // Two separate devices stand in for two processes. Only valid once `SetUp()` has
    // succeeded (i.e. inside a test that wasn't skipped).
    std::optional< objs::VulkanGpu > exporter_ = std::nullopt;
    std::optional< objs::VulkanGpu > importer_ = std::nullopt;
};

TEST_F( SharedImageTest, CreateFillsInTheInfoAnImporterNeeds )
{
    auto const image = SharedImage::create( exporter_->device( ), image_settings );
    ASSERT_TRUE( image.has_value( ) ) << image.error( ).error_message( );

    EXPECT_EQ( image->info( ).settings.extent, image_settings.extent );
    EXPECT_EQ( image->info( ).settings.format, image_settings.format );
    EXPECT_GE( image->info( ).allocation_size, image->image( ).memory_requirements( ).size );
}

TEST_F( SharedImageTest, RejectsInvalidSettingsAndHandles )
{
    // No extent.
    EXPECT_FALSE(
        SharedImage::create( exporter_->device( ), { .format = vk::Format::eR8G8B8A8Unorm } )
            .has_value( )
    );

    // No handle.
    auto const imported = SharedImage::
        import( importer_->device( ), { .settings = image_settings }, ipc::NativeHandle{ } );
    EXPECT_FALSE( imported.has_value( ) );
}

TEST_F( SharedImageTest, ImporterSeesTheExportersPixels )
{
    constexpr auto pixel = std::array< uint8, 4 >{ 255U, 0U, 255U, 255U };

    auto exported_result = SharedImage::create( exporter_->device( ), image_settings );
    ASSERT_TRUE( exported_result.has_value( ) ) << exported_result.error( ).error_message( );
    auto& exported = exported_result.value( );

    auto const cleared = submit_and_wait( *exporter_, [ & ]( vk::CommandBuffer const& commands ) {
        commands.pipelineBarrier(
            vk::PipelineStageFlagBits::eTopOfPipe,
            vk::PipelineStageFlagBits::eTransfer,
            { },
            { },
            { },
            vk::ImageMemoryBarrier{ }
                .setImage( exported.image( ).get( ) )
                .setSubresourceRange( color_range( ) )
                .setOldLayout( vk::ImageLayout::eUndefined )
                .setNewLayout( vk::ImageLayout::eTransferDstOptimal )
                .setDstAccessMask( vk::AccessFlagBits::eTransferWrite )
                .setSrcQueueFamilyIndex( vk::QueueFamilyIgnored )
                .setDstQueueFamilyIndex( vk::QueueFamilyIgnored )
        );
        commands.clearColorImage(
            exported.image( ).get( ),
            vk::ImageLayout::eTransferDstOptimal,
            vk::ClearColorValue{ std::array{ 1.0F, 0.0F, 1.0F, 1.0F } },
            color_range( )
        );
        // Hand the image to the external queue family.
        commands.pipelineBarrier(
            vk::PipelineStageFlagBits::eTransfer,
            vk::PipelineStageFlagBits::eBottomOfPipe,
            { },
            { },
            { },
            vk::ImageMemoryBarrier{ }
                .setImage( exported.image( ).get( ) )
                .setSubresourceRange( color_range( ) )
                .setOldLayout( vk::ImageLayout::eTransferDstOptimal )
                .setNewLayout( vk::ImageLayout::eTransferSrcOptimal )
                .setSrcAccessMask( vk::AccessFlagBits::eTransferWrite )
                .setSrcQueueFamilyIndex( graphics_family( *exporter_ ) )
                .setDstQueueFamilyIndex( vk::QueueFamilyExternal )
        );
    } );
    ASSERT_TRUE( cleared.has_value( ) ) << cleared.error( ).error_message( );

    auto handle = exported.export_handle( );
    ASSERT_TRUE( handle.has_value( ) ) << handle.error( ).error_message( );

    auto imported_result = SharedImage::
        import( importer_->device( ), exported.info( ), std::move( handle.value( ) ) );
    ASSERT_TRUE( imported_result.has_value( ) ) << imported_result.error( ).error_message( );
    auto& imported = imported_result.value( );

    // Read the pixels back through the importing device.
    auto readback_result = Buffer::create(
        importer_->device( ),
        { .size = 4U * 4U * pixel.size( ), .usage = vk::BufferUsageFlagBits::eTransferDst }
    );
    ASSERT_TRUE( readback_result.has_value( ) ) << readback_result.error( ).error_message( );
    auto& readback = readback_result.value( );

    auto const readback_type = importer_->physical_device( ).find_memory_type_index(
        { readback.memory_requirements( ) },
        vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent
    );
    ASSERT_TRUE( readback_type.has_value( ) );

    auto readback_memory_result = DeviceMemory::create(
        importer_->device( ),
        {
            .allocation_size   = readback.memory_requirements( ).size,
            .memory_type_index = readback_type.value( ),
        }
    );
    ASSERT_TRUE( readback_memory_result.has_value( ) );
    auto& readback_memory = readback_memory_result.value( );

    ASSERT_EQ(
        importer_->device( ).get( ).bindBufferMemory( readback.get( ), readback_memory.get( ), 0U ),
        vk::Result::eSuccess
    );

    auto const copied = submit_and_wait( *importer_, [ & ]( vk::CommandBuffer const& commands ) {
        commands.pipelineBarrier(
            vk::PipelineStageFlagBits::eTopOfPipe,
            vk::PipelineStageFlagBits::eTransfer,
            { },
            { },
            { },
            vk::ImageMemoryBarrier{ }
                .setImage( imported.image( ).get( ) )
                .setSubresourceRange( color_range( ) )
                .setOldLayout( vk::ImageLayout::eTransferDstOptimal )
                .setNewLayout( vk::ImageLayout::eTransferSrcOptimal )
                .setDstAccessMask( vk::AccessFlagBits::eTransferRead )
                .setSrcQueueFamilyIndex( vk::QueueFamilyExternal )
                .setDstQueueFamilyIndex( graphics_family( *importer_ ) )
        );
        commands.copyImageToBuffer(
            imported.image( ).get( ),
            vk::ImageLayout::eTransferSrcOptimal,
            readback.get( ),
            vk::BufferImageCopy{ }
                .setImageSubresource(
                    vk::ImageSubresourceLayers{ }
                        .setAspectMask( vk::ImageAspectFlagBits::eColor )
                        .setLayerCount( 1U )
                )
                .setImageExtent( { 4U, 4U, 1U } )
        );
        commands.pipelineBarrier(
            vk::PipelineStageFlagBits::eTransfer,
            vk::PipelineStageFlagBits::eHost,
            { },
            vk::MemoryBarrier{ }
                .setSrcAccessMask( vk::AccessFlagBits::eTransferWrite )
                .setDstAccessMask( vk::AccessFlagBits::eHostRead ),
            { },
            { }
        );
    } );
    ASSERT_TRUE( copied.has_value( ) ) << copied.error( ).error_message( );

    auto const mapped = readback_memory.map( );
    ASSERT_TRUE( mapped.has_value( ) );
    for ( auto i = 0U; i < 16U; ++i )
    {
        for ( auto channel = 0U; channel < pixel.size( ); ++channel )
        {
            ASSERT_EQ( mapped.value( )[ ( i * pixel.size( ) ) + channel ], pixel[ channel ] )
                << "pixel " << i << " channel " << channel;
        }
    }
}

} // namespace
} // namespace ltb::vlk

#endif // defined( LTB_IPC_SUPPORTED )
