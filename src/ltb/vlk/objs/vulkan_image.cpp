// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/objs/vulkan_image.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device_memory_utils.hpp"

namespace ltb::vlk::objs
{

VulkanImage::VulkanImage( Image image, DeviceMemory memory )
    : image_( std::move( image ) )
    , memory_( std::move( memory ) )
{
}

auto VulkanImage::create( VulkanGpu const& gpu, VulkanImageSettings settings )
    -> utils::Result< VulkanImage >
{
    auto const& device = gpu.device( );

    LTB_CHECK( auto image, Image::create( device, std::move( settings.image ) ) );

    LTB_CHECK(
        auto chunk,
        allocate_memory_chunk(
            device,
            { image.memory_requirements( ) },
            settings.memory_properties
        )
    );

    VK_CHECK( device.get( ).bindImageMemory(
        image.get( ),
        chunk.memory.get( ),
        chunk.layout.ranges.front( ).offset
    ) );

    return VulkanImage{ std::move( image ), std::move( chunk.memory ) };
}

auto VulkanImage::image( ) const -> Image const&
{
    return image_;
}

auto VulkanImage::image( ) -> Image&
{
    return image_;
}

auto VulkanImage::memory( ) const -> DeviceMemory const&
{
    return memory_;
}

auto VulkanImage::memory( ) -> DeviceMemory&
{
    return memory_;
}

} // namespace ltb::vlk::objs
