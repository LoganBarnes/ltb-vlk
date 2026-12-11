// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/rt/ray_tracing_setup.hpp"

namespace ltb::vlk
{

auto enable_ray_tracing( objs::VulkanGpuSettings& settings ) -> void
{
    settings.device.extra_features.insert(
        settings.device.extra_features.end( ),
        {
            DeviceFeatures::enable( {
                &vk::PhysicalDeviceBufferDeviceAddressFeatures::bufferDeviceAddress,
            } ),
            DeviceFeatures::enable( {
                &vk::PhysicalDeviceAccelerationStructureFeaturesKHR::accelerationStructure,
            } ),
            DeviceFeatures::enable( {
                &vk::PhysicalDeviceRayTracingPipelineFeaturesKHR::rayTracingPipeline,
            } ),
        }
    );

    // The extensions these two depend on are part of Vulkan 1.2, apart from deferred
    // host operations.
    settings.device.extensions.insert(
        settings.device.extensions.end( ),
        {
            VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME,
            VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME,
            VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME,
        }
    );

    settings.descriptor_pool.pool_sizes.emplace_back(
        vk::DescriptorType::eAccelerationStructureKHR,
        DescriptorPoolSettings::default_descriptor_size
    );
}

} // namespace ltb::vlk
