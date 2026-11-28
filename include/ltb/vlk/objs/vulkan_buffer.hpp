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

struct VulkanBufferSettings
{
    MemoryLayout layout = { };

    vk::BufferCreateFlags buffer_flags        = { };
    vk::BufferUsageFlags  buffer_usage        = vk::BufferUsageFlagBits::eVertexBuffer;
    vk::SharingMode       buffer_sharing_mode = vk::SharingMode::eExclusive;

    vk::MemoryPropertyFlags memory_properties = { };

    bool store_mapped_value = false;
};

class VulkanBuffer
{
public:
    /// \brief Creates a buffer with its own memory, bound and (optionally) mapped.
    static auto create( VulkanGpu const& gpu, VulkanBufferSettings settings )
        -> utils::Result< VulkanBuffer >;

    [[nodiscard( "Const getter" )]]
    auto layout( ) const -> MemoryLayout const&;
    auto layout( ) -> MemoryLayout&;

    [[nodiscard( "Const getter" )]]
    auto buffer( ) const -> Buffer const&;
    auto buffer( ) -> Buffer&;

    [[nodiscard( "Const getter" )]]
    auto memory( ) const -> DeviceMemory const&;
    auto memory( ) -> DeviceMemory&;

    [[nodiscard( "Const getter" )]]
    auto mapped_data( ) const -> uint8*;

private:
    VulkanBuffer( MemoryLayout layout, Buffer buffer, DeviceMemory memory, uint8* mapped_data );

    // The memory is destroyed before the buffer it backs (member order).
    MemoryLayout layout_;
    Buffer       buffer_;
    DeviceMemory memory_;

    /// \brief Null unless the buffer was created with `store_mapped_value`.
    uint8* mapped_data_;
};

} // namespace ltb::vlk::objs
