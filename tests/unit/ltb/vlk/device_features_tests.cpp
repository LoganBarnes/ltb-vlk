// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/device_features.hpp"

// external
#include <gtest/gtest.h>

// standard
#include <cstring>

namespace ltb::vlk
{
namespace
{

// Five features, in this order: rayTracingPipeline, ...ShaderGroupHandleCaptureReplay,
// ...ShaderGroupHandleCaptureReplayMixed, ...TraceRaysIndirect, rayTraversalPrimitiveCulling.
using RayTracing = vk::PhysicalDeviceRayTracingPipelineFeaturesKHR;

/// \brief The struct Vulkan would be given.
auto as_struct( DeviceFeatures features, void* const next = nullptr ) -> RayTracing
{
    auto result = RayTracing{ };
    std::memcpy( &result, features.chain_in_front_of( next ), sizeof( result ) );
    return result;
}

TEST( DeviceFeaturesTest, EnablesOnlyTheGivenFeatures )
{
    auto const features = DeviceFeatures::enable( {
        &RayTracing::rayTracingPipeline,
        &RayTracing::rayTracingPipelineTraceRaysIndirect,
    } );

    EXPECT_EQ(
        features.structure_type( ),
        vk::StructureType::ePhysicalDeviceRayTracingPipelineFeaturesKHR
    );
    EXPECT_GE( features.feature_count( ), 5UZ );

    EXPECT_TRUE( features.is_enabled( 0UZ ) );
    EXPECT_FALSE( features.is_enabled( 1UZ ) );
    EXPECT_FALSE( features.is_enabled( 2UZ ) );
    EXPECT_TRUE( features.is_enabled( 3UZ ) );
    EXPECT_FALSE( features.is_enabled( 4UZ ) );

    // Past the end of the struct.
    EXPECT_FALSE( features.is_enabled( 100UZ ) );
}

TEST( DeviceFeaturesTest, IsTheStructVulkanExpects )
{
    auto next = vk::PhysicalDeviceAccelerationStructureFeaturesKHR{ };

    auto const vulkan_struct = as_struct(
        DeviceFeatures::enable( { &RayTracing::rayTraversalPrimitiveCulling } ),
        &next
    );

    EXPECT_EQ(
        vulkan_struct.sType,
        vk::StructureType::ePhysicalDeviceRayTracingPipelineFeaturesKHR
    );
    EXPECT_EQ( vulkan_struct.pNext, &next );
    EXPECT_FALSE( vulkan_struct.rayTracingPipeline );
    EXPECT_FALSE( vulkan_struct.rayTracingPipelineTraceRaysIndirect );
    EXPECT_TRUE( vulkan_struct.rayTraversalPrimitiveCulling );
}

TEST( DeviceFeaturesTest, ClearedKeepsTheTypeAndNoFeatures )
{
    auto const features = DeviceFeatures::enable( { &RayTracing::rayTracingPipeline } );
    auto const cleared  = features.cleared( );

    EXPECT_EQ( cleared.structure_type( ), features.structure_type( ) );
    EXPECT_EQ( cleared.feature_count( ), features.feature_count( ) );
    EXPECT_FALSE( cleared.is_enabled( 0UZ ) );
}

TEST( DeviceFeaturesTest, FindsTheFirstFeatureAGpuDoesNotSupport )
{
    auto const requested = DeviceFeatures::enable( {
        &RayTracing::rayTracingPipeline,
        &RayTracing::rayTracingPipelineTraceRaysIndirect,
        &RayTracing::rayTraversalPrimitiveCulling,
    } );

    auto const supports_one = DeviceFeatures::enable( { &RayTracing::rayTracingPipeline } );
    EXPECT_EQ( first_unsupported_feature( requested, supports_one ), 3UZ );

    EXPECT_EQ( first_unsupported_feature( requested, requested.cleared( ) ), 0UZ );
}

TEST( DeviceFeaturesTest, AGpuMaySupportMoreThanIsRequested )
{
    auto const requested = DeviceFeatures::enable( { &RayTracing::rayTracingPipeline } );
    auto const supported = DeviceFeatures::enable( {
        &RayTracing::rayTracingPipeline,
        &RayTracing::rayTraversalPrimitiveCulling,
    } );

    EXPECT_EQ( first_unsupported_feature( requested, supported ), std::nullopt );
    EXPECT_EQ( first_unsupported_feature( requested.cleared( ), supported ), std::nullopt );
}

} // namespace
} // namespace ltb::vlk
