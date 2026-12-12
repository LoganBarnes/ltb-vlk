// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/utils/result.hpp"
#include "ltb/vlk/fwd.hpp"
#include "ltb/vlk/vulkan.hpp"

// standard
#include <cstddef>

namespace ltb::vlk
{

/// \brief A device's ray tracing functions.
///
/// The Vulkan library only exports core functions, so extension functions are looked up
/// from the device that enabled the extension. Pass this as the last argument (the
/// dispatcher) of a `vk::` ray tracing call, e.g.
/// `command_buffer.traceRaysKHR( ..., functions )`. It only holds function pointers, so
/// it can be copied freely, and is valid for as long as the device is.
struct RayTracingFunctions
{
    /// \brief Fails if the device wasn't created for ray tracing (see `enable_ray_tracing`).
    static auto create( Device const& device ) -> utils::Result< RayTracingFunctions >;

    // Named after the functions they point to, which is how a dispatcher's are found.
    PFN_vkCreateAccelerationStructureKHR        vkCreateAccelerationStructureKHR        = nullptr;
    PFN_vkDestroyAccelerationStructureKHR       vkDestroyAccelerationStructureKHR       = nullptr;
    PFN_vkGetAccelerationStructureBuildSizesKHR vkGetAccelerationStructureBuildSizesKHR = nullptr;
    PFN_vkGetAccelerationStructureDeviceAddressKHR vkGetAccelerationStructureDeviceAddressKHR
        = nullptr;
    PFN_vkCmdBuildAccelerationStructuresKHR  vkCmdBuildAccelerationStructuresKHR  = nullptr;
    PFN_vkCreateRayTracingPipelinesKHR       vkCreateRayTracingPipelinesKHR       = nullptr;
    PFN_vkGetRayTracingShaderGroupHandlesKHR vkGetRayTracingShaderGroupHandlesKHR = nullptr;
    PFN_vkCmdTraceRaysKHR                    vkCmdTraceRaysKHR                    = nullptr;

    /// \brief Checked by the `vk::` functions a dispatcher is passed to.
    [[nodiscard( "Const getter" )]]
    auto getVkHeaderVersion( ) const -> std::size_t;
};

} // namespace ltb::vlk

// Vulkan-Hpp 1.4.335 to 1.4.337 only take a dispatcher that this trait is specialized for.
// Earlier and later versions take any type with the functions' members, and don't have it.
#if VK_HEADER_VERSION >= 335 && VK_HEADER_VERSION <= 337
template <>
struct VULKAN_HPP_NAMESPACE::detail::isDispatchLoader< ltb::vlk::RayTracingFunctions >
{
    static constexpr bool value = true;
};
#endif
