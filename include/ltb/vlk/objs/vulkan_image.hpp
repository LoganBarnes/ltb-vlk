// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/vlk/device_memory.hpp"
#include "ltb/vlk/image.hpp"
#include "ltb/vlk/objs/vulkan_gpu.hpp"

namespace ltb::vlk::objs
{

struct VulkanImageSettings
{
    ImageSettings           image             = { };
    vk::MemoryPropertyFlags memory_properties = vk::MemoryPropertyFlagBits::eDeviceLocal;
};

class VulkanImage
{
public:
    /// \brief Creates an image with its own memory bound to it.
    static auto create( VulkanGpu const& gpu, VulkanImageSettings settings )
        -> utils::Result< VulkanImage >;

    [[nodiscard( "Const getter" )]]
    auto image( ) const -> Image const&;
    auto image( ) -> Image&;

    [[nodiscard( "Const getter" )]]
    auto memory( ) const -> DeviceMemory const&;
    auto memory( ) -> DeviceMemory&;

private:
    VulkanImage( Image image, DeviceMemory memory );

    // The memory is destroyed before the image it backs (member order).
    Image        image_;
    DeviceMemory memory_;
};

} // namespace ltb::vlk::objs
