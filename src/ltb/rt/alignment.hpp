// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/vlk/vulkan.hpp"

namespace ltb::vlk
{

/// \brief `value` rounded up to a multiple of `alignment` (which may be 0, for none).
constexpr auto align_up( vk::DeviceSize const value, vk::DeviceSize const alignment )
    -> vk::DeviceSize
{
    return ( 0U == alignment ) ? value : ( ( value + alignment - 1U ) / alignment ) * alignment;
}

} // namespace ltb::vlk
