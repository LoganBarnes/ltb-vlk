// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/utils/result.hpp"
#include "ltb/vlk/fwd.hpp"
#include "ltb/vlk/vulkan.hpp"

namespace ltb::vlk
{

auto copy_buffer(
    vk::CommandBuffer const&             command_buffer,
    vk::Queue const&                     submit_queue,
    Buffer const&                        src_buffer,
    Buffer const&                        dst_buffer,
    std::vector< vk::BufferCopy > const& buffer_regions
) -> utils::Result< void >;

auto copy_buffer(
    Device const&                        device,
    CommandPool const&                   command_pool,
    vk::Queue const&                     submit_queue,
    Buffer const&                        src_buffer,
    Buffer const&                        dst_buffer,
    std::vector< vk::BufferCopy > const& buffer_regions
) -> utils::Result< void >;

/// \brief The address shaders and acceleration structure builds use to reach `buffer`,
///        which has to have been created with
///        `vk::BufferUsageFlagBits::eShaderDeviceAddress` on a device with the
///        `bufferDeviceAddress` feature enabled.
[[nodiscard( "Const computation" )]]
auto buffer_device_address( Device const& device, Buffer const& buffer ) -> vk::DeviceAddress;

} // namespace ltb::vlk
