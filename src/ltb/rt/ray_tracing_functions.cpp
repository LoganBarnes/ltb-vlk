// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/rt/ray_tracing_functions.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device.hpp"

namespace ltb::vlk
{
namespace
{

/// \brief Looks up `name` and stores it in `function`. False if the device doesn't have it.
template < typename Function >
auto load( vk::Device const& device, char const* const name, Function& function ) -> bool
{
    function = reinterpret_cast< Function >( device.getProcAddr( name ) );
    return nullptr != function;
}

} // namespace

// The name has to match the member, so it is only written once.
#define LTB_VLK_LOAD( name ) load( vk_device, #name, functions.name )

auto RayTracingFunctions::create( Device const& device ) -> utils::Result< RayTracingFunctions >
{
    auto const& vk_device = device.get( );
    auto        functions = RayTracingFunctions{ };

    auto const loaded = LTB_VLK_LOAD( vkCreateAccelerationStructureKHR )
                     && LTB_VLK_LOAD( vkDestroyAccelerationStructureKHR )
                     && LTB_VLK_LOAD( vkGetAccelerationStructureBuildSizesKHR )
                     && LTB_VLK_LOAD( vkGetAccelerationStructureDeviceAddressKHR )
                     && LTB_VLK_LOAD( vkCmdBuildAccelerationStructuresKHR )
                     && LTB_VLK_LOAD( vkCreateRayTracingPipelinesKHR )
                     && LTB_VLK_LOAD( vkGetRayTracingShaderGroupHandlesKHR )
                     && LTB_VLK_LOAD( vkCmdTraceRaysKHR );
    if ( !loaded )
    {
        return LTB_MAKE_UNEXPECTED_ERROR(
            "The device wasn't created for ray tracing. Call vlk::enable_ray_tracing() on "
            "the settings the GPU is created with"
        );
    }
    return functions;
}

#undef LTB_VLK_LOAD

auto RayTracingFunctions::getVkHeaderVersion( ) const -> std::size_t
{
    return VK_HEADER_VERSION;
}

} // namespace ltb::vlk
