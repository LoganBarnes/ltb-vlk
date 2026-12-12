// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/vlk/buffer.hpp"
#include "ltb/vlk/device_memory.hpp"
#include "ltb/vlk/image.hpp"

namespace ltb::vlk
{

/// \brief One allocation and where each resource goes inside it.
struct MemoryChunk
{
    DeviceMemory memory;
    MemoryLayout layout;
};

/// \brief Allocates one block of memory big enough for everything in `memory_requirements`,
///        with a range (in the same order) for each of them.
auto allocate_memory_chunk(
    Device const&                                device,
    std::vector< vk::MemoryRequirements > const& memory_requirements,
    vk::MemoryPropertyFlags                      memory_properties,
    vk::MemoryAllocateFlags                      allocate_flags = { }
) -> utils::Result< MemoryChunk >;

auto append_memory_size(
    MemoryLayout&                 memory_layout,
    vk::MemoryRequirements const& memory_requirements
) -> void;

auto append_memory_size_n(
    MemoryLayout&                 memory_layout,
    vk::MemoryRequirements const& memory_requirements,
    uint32                        count
) -> void;

} // namespace ltb::vlk
