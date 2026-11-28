// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/vlk/buffer.hpp"
#include "ltb/vlk/device_memory.hpp"
#include "ltb/vlk/objs/vulkan_gpu.hpp"

namespace ltb::vlk::objs
{

struct VulkanBuffersSettings
{
    std::vector< BufferSettings > buffers           = { };
    vk::MemoryPropertyFlags       memory_properties = { };
};

class VulkanBuffers
{
public:
    /// \brief Creates several buffers that share one block of memory.
    static auto create( VulkanGpu const& gpu, VulkanBuffersSettings const& settings )
        -> utils::Result< VulkanBuffers >;

    [[nodiscard( "Const getter" )]]
    auto layout( ) const -> MemoryLayout const&;
    auto layout( ) -> MemoryLayout&;

    [[nodiscard( "Const getter" )]]
    auto buffers( ) const -> std::vector< Buffer > const&;

    [[nodiscard( "Const getter" )]]
    auto memory( ) const -> DeviceMemory const&;
    auto memory( ) -> DeviceMemory&;

private:
    VulkanBuffers( std::vector< Buffer > buffers, MemoryLayout layout, DeviceMemory memory );

    // The memory is destroyed before the buffers it backs (member order).
    std::vector< Buffer > buffers_;
    MemoryLayout          layout_;
    DeviceMemory          memory_;
};

} // namespace ltb::vlk::objs
