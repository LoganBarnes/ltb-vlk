// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/rt/ray_tracing_setup.hpp"

// external
#include <gtest/gtest.h>

// standard
#include <algorithm>
#include <string_view>

namespace ltb::vlk
{
namespace
{

auto has_extension( DeviceSettings const& settings, std::string_view const name ) -> bool
{
    return std::ranges::any_of( settings.extensions, [ name ]( char const* const extension ) {
        return name == extension;
    } );
}

TEST( RayTracingSetupTest, RequiresTheExtensionsAndKeepsTheOthers )
{
    auto settings = objs::VulkanGpuSettings{ };
    enable_ray_tracing( settings );

    EXPECT_TRUE( has_extension( settings.device, VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME ) );
    EXPECT_TRUE( has_extension( settings.device, VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME ) );
    EXPECT_TRUE( has_extension( settings.device, VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME ) );
    EXPECT_TRUE( has_extension( settings.device, VK_KHR_SWAPCHAIN_EXTENSION_NAME ) );
}

TEST( RayTracingSetupTest, EnablesTheFeaturesAndKeepsTheOthers )
{
    auto settings = objs::VulkanGpuSettings{ };
    settings.device.extra_features.push_back(
        DeviceFeatures::enable( {
            &vk::PhysicalDeviceRobustness2FeaturesEXT::nullDescriptor,
        } )
    );
    enable_ray_tracing( settings );

    // The first feature of each struct is the one that turns the extension on.
    using enum vk::StructureType;
    for ( auto const type : {
              ePhysicalDeviceRobustness2FeaturesEXT,
              ePhysicalDeviceBufferDeviceAddressFeatures,
              ePhysicalDeviceAccelerationStructureFeaturesKHR,
              ePhysicalDeviceRayTracingPipelineFeaturesKHR,
          } )
    {
        auto const features = std::ranges::
            find( settings.device.extra_features, type, &DeviceFeatures::structure_type );
        ASSERT_NE( features, settings.device.extra_features.end( ) ) << vk::to_string( type );
        if ( ePhysicalDeviceRobustness2FeaturesEXT != type )
        {
            EXPECT_TRUE( features->is_enabled( 0UZ ) ) << vk::to_string( type );
        }
    }
    EXPECT_EQ( settings.device.extra_features.size( ), 4UZ );
}

TEST( RayTracingSetupTest, MakesRoomForAccelerationStructureDescriptors )
{
    auto settings = objs::VulkanGpuSettings{ };
    enable_ray_tracing( settings );

    EXPECT_TRUE(
        std::ranges::
            any_of( settings.descriptor_pool.pool_sizes, []( vk::DescriptorPoolSize const& size ) {
                return ( vk::DescriptorType::eAccelerationStructureKHR == size.type )
                    && ( size.descriptorCount > 0U );
            } )
    );
}

} // namespace
} // namespace ltb::vlk
