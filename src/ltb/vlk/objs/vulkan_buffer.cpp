// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/objs/vulkan_buffer.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device_memory_utils.hpp"

namespace ltb::vlk::objs
{

VulkanBuffer::VulkanBuffer(
    MemoryLayout layout,
    Buffer       buffer,
    DeviceMemory memory,
    uint8* const mapped_data
)
    : layout_( std::move( layout ) )
    , buffer_( std::move( buffer ) )
    , memory_( std::move( memory ) )
    , mapped_data_( mapped_data )
{
}

auto VulkanBuffer::create( VulkanGpu const& gpu, VulkanBufferSettings settings )
    -> utils::Result< VulkanBuffer >
{
    auto const& device = gpu.device( );

    LTB_CHECK(
        auto buffer,
        Buffer::create(
            device,
            {
                .flags        = settings.buffer_flags,
                .size         = settings.layout.total_size,
                .usage        = settings.buffer_usage,
                .sharing_mode = settings.buffer_sharing_mode,
            }
        )
    );

    // A buffer whose address is used needs memory that was allocated for that.
    auto allocate_flags = vk::MemoryAllocateFlags{ };
    if ( settings.buffer_usage & vk::BufferUsageFlagBits::eShaderDeviceAddress )
    {
        allocate_flags |= vk::MemoryAllocateFlagBits::eDeviceAddress;
    }

    LTB_CHECK(
        auto chunk,
        allocate_memory_chunk(
            device,
            { buffer.memory_requirements( ) },
            settings.memory_properties,
            allocate_flags
        )
    );
    auto const& memory_range = chunk.layout.ranges.front( );
    LTB_CHECK_VALID( settings.layout.total_size <= memory_range.size );

    VK_CHECK(
        device.get( ).bindBufferMemory( buffer.get( ), chunk.memory.get( ), memory_range.offset )
    );

    auto* mapped_data = static_cast< uint8* >( nullptr );
    if ( settings.store_mapped_value )
    {
        LTB_CHECK( mapped_data, chunk.memory.map( memory_range, { } ) );
    }

    return VulkanBuffer{
        std::move( settings.layout ),
        std::move( buffer ),
        std::move( chunk.memory ),
        mapped_data,
    };
}

auto VulkanBuffer::layout( ) const -> MemoryLayout const&
{
    return layout_;
}

auto VulkanBuffer::layout( ) -> MemoryLayout&
{
    return layout_;
}

auto VulkanBuffer::buffer( ) const -> Buffer const&
{
    return buffer_;
}

auto VulkanBuffer::buffer( ) -> Buffer&
{
    return buffer_;
}

auto VulkanBuffer::memory( ) const -> DeviceMemory const&
{
    return memory_;
}

auto VulkanBuffer::memory( ) -> DeviceMemory&
{
    return memory_;
}

auto VulkanBuffer::mapped_data( ) const -> uint8*
{
    return mapped_data_;
}

} // namespace ltb::vlk::objs
