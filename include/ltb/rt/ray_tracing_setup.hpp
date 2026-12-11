// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/vlk/objs/vulkan_gpu.hpp"

namespace ltb::vlk
{

/// \brief Changes `settings` so the GPU created from them can trace rays: only a device
///        with the ray tracing extensions is selected, their features are enabled, and
///        the descriptor pool has room for acceleration structures.
///
/// \code
/// auto settings = vlk::objs::VulkanGpuSettings{ };
/// vlk::enable_ray_tracing( settings );
/// LTB_CHECK( auto gpu, vlk::objs::VulkanGpu::create( window, std::move( settings ) ) );
/// LTB_CHECK( auto const functions, vlk::RayTracingFunctions::create( gpu.device( ) ) );
/// \endcode
auto enable_ray_tracing( objs::VulkanGpuSettings& settings ) -> void;

} // namespace ltb::vlk
