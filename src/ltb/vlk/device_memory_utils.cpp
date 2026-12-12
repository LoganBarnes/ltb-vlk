// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/device_memory_utils.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device.hpp"
#include "ltb/vlk/physical_device.hpp"
#include "ltb/vlk/vector_utils.hpp"

// external
#include <spdlog/spdlog.h>

namespace ltb::vlk
{

auto allocate_memory_chunk(
    Device const&                                device,
    std::vector< vk::MemoryRequirements > const& memory_requirements,
    vk::MemoryPropertyFlags const                memory_properties,
    vk::MemoryAllocateFlags const                allocate_flags
) -> utils::Result< MemoryChunk >
{
    auto memory_layout = compute_memory_layout( memory_requirements );

    LTB_CHECK(
        auto const memory_type_index,
        device.physical_device( ).find_memory_type_index( memory_requirements, memory_properties )
    );

    LTB_CHECK(
        auto memory,
        DeviceMemory::create(
            device,
            {
                .allocation_size   = memory_layout.total_size,
                .memory_type_index = memory_type_index,
                .allocate_flags    = allocate_flags,
            }
        )
    );

    return MemoryChunk{ std::move( memory ), std::move( memory_layout ) };
}

auto append_memory_size(
    MemoryLayout&                 memory_layout,
    vk::MemoryRequirements const& memory_requirements
) -> void
{
    auto offset = memory_layout.total_size;
    if ( 0U != memory_requirements.alignment )
    {
        // Each resource must be aligned to its own requirement.
        auto const alignment_remainder = offset % memory_requirements.alignment;
        if ( 0U != alignment_remainder )
        {
            offset += memory_requirements.alignment - alignment_remainder;
        }
    }

    memory_layout.ranges.push_back( {
        .size   = memory_requirements.size,
        .offset = offset,
    } );
    memory_layout.total_size = offset + memory_requirements.size;
}

auto append_memory_size_n(
    MemoryLayout&                 memory_layout,
    vk::MemoryRequirements const& requirements,
    uint32 const                  count
) -> void
{
    memory_layout = { };
    memory_layout.ranges.reserve( count );

    for ( auto i = 0U; i < count; ++i )
    {
        append_memory_size( memory_layout, requirements );
    }
}

} // namespace ltb::vlk
