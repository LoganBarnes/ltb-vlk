// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/objs/vulkan_buffers.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device_memory_utils.hpp"
#include "ltb/vlk/vector_utils.hpp"

namespace ltb::vlk::objs
{
namespace
{

struct BindBufferMemory
{
    vk::Device       device;
    vk::DeviceMemory memory;

    auto operator( )( Buffer const& buffer, MemoryRange const& range ) const -> vk::Result
    {
        return device.bindBufferMemory( buffer.get( ), memory, range.offset );
    }
};

} // namespace

VulkanBuffers::VulkanBuffers(
    std::vector< Buffer > buffers,
    MemoryLayout          layout,
    DeviceMemory          memory
)
    : buffers_( std::move( buffers ) )
    , layout_( std::move( layout ) )
    , memory_( std::move( memory ) )
{
}

auto VulkanBuffers::create( VulkanGpu const& gpu, VulkanBuffersSettings const& settings )
    -> utils::Result< VulkanBuffers >
{
    LTB_CHECK_VALID(
        !settings.buffers.empty( ),
        "VulkanBuffersSettings::buffers needs at least one buffer"
    );

    auto const& device = gpu.device( );

    auto buffers = std::vector< Buffer >{ };
    buffers.reserve( settings.buffers.size( ) );
    for ( auto const& buffer_settings : settings.buffers )
    {
        LTB_CHECK( auto buffer, Buffer::create( device, buffer_settings ) );
        buffers.push_back( std::move( buffer ) );
    }

    LTB_CHECK(
        auto chunk,
        allocate_memory_chunk(
            device,
            get_member_functions( buffers, &Buffer::memory_requirements ),
            settings.memory_properties
        )
    );
    LTB_CHECK_VALID( chunk.layout.ranges.size( ) == buffers.size( ) );

    auto const bind = BindBufferMemory{ device.get( ), chunk.memory.get( ) };
    for ( auto i = 0UZ; i < buffers.size( ); ++i )
    {
        VK_CHECK( bind( buffers[ i ], chunk.layout.ranges[ i ] ) );
    }

    return VulkanBuffers{
        std::move( buffers ),
        std::move( chunk.layout ),
        std::move( chunk.memory ),
    };
}

auto VulkanBuffers::layout( ) const -> MemoryLayout const&
{
    return layout_;
}

auto VulkanBuffers::layout( ) -> MemoryLayout&
{
    return layout_;
}

auto VulkanBuffers::buffers( ) const -> std::vector< Buffer > const&
{
    return buffers_;
}

auto VulkanBuffers::memory( ) const -> DeviceMemory const&
{
    return memory_;
}

auto VulkanBuffers::memory( ) -> DeviceMemory&
{
    return memory_;
}

} // namespace ltb::vlk::objs
