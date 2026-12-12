// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/rt/ray_tracing_functions.hpp"
#include "ltb/vlk/descriptor_set_layout.hpp"
#include "ltb/vlk/descriptor_sets.hpp"
#include "ltb/vlk/objs/vulkan_buffer.hpp"
#include "ltb/vlk/pipeline_layout.hpp"
#include "ltb/vlk/shader_module.hpp"

// standard
#include <vector>

namespace ltb::vlk
{

struct RayTracingPipelineSettings
{
    // The `stage` of every shader here is set by `RayTracingPipeline::create`.

    /// \brief Run once per pixel (or whatever `trace_rays` is given), to trace rays. It is
    ///        the only shader that can: a hit or miss shader reports back to it instead
    ///        (a ray recursion depth of 1, which every device supports).
    ShaderModuleSettings ray_generation = { };

    /// \brief Run when a ray hits nothing. A ray picks one by its position in this list
    ///        (the `missIndex` argument of `traceRayEXT`).
    std::vector< ShaderModuleSettings > miss = { };

    /// \brief Run for the closest triangle a ray hits. Every instance made by
    ///        `make_instance` uses the first one.
    std::vector< ShaderModuleSettings > closest_hit = { };

    /// \brief The bindings of the pipeline's one descriptor set.
    std::vector< vk::DescriptorSetLayoutBinding > uniform_bindings       = { };
    std::vector< vk::PushConstantRange >          uniform_push_constants = { };
};

/// \brief The sizes of a device's shader group handles
///        (from `vk::PhysicalDeviceRayTracingPipelinePropertiesKHR`).
struct ShaderGroupHandleSizes
{
    vk::DeviceSize handle_size      = 0U;
    vk::DeviceSize handle_alignment = 0U;
    vk::DeviceSize base_alignment   = 0U;
};

/// \brief Where each kind of shader's handles go in a shader binding table.
struct ShaderBindingTableLayout
{
    /// \brief Bytes from one handle to the next.
    vk::DeviceSize stride = 0U;

    // Offsets are from the start of the table.
    MemoryRange ray_generation = { };
    MemoryRange miss           = { };
    MemoryRange hit            = { };

    vk::DeviceSize total_size = 0U;
};

/// \brief Lays out a table with one ray generation shader, then the miss shaders, then
///        the hit groups, each kind starting at the alignment the device asks for.
[[nodiscard( "Const computation" )]]
auto compute_shader_binding_table_layout(
    ShaderGroupHandleSizes const& sizes,
    uint32                        miss_count,
    uint32                        hit_count
) -> ShaderBindingTableLayout;

/// \brief A pipeline that traces rays, with its shaders, one descriptor set and the shader
///        binding table that tells Vulkan which shader to run for a ray.
class RayTracingPipeline
{
public:
    static auto create(
        objs::VulkanGpu const&     gpu,
        RayTracingFunctions const& functions,
        RayTracingPipelineSettings settings
    ) -> utils::Result< RayTracingPipeline >;

    /// \brief Binds the pipeline and its descriptor set.
    auto bind( vk::CommandBuffer const& command_buffer ) const -> void;

    /// \brief Runs the ray generation shader once for every pixel of `extent`. The
    ///        pipeline has to be bound.
    auto trace_rays( vk::CommandBuffer const& command_buffer, vk::Extent2D extent ) const -> void;

    /// \brief The set to write the pipeline's resources to (`updateDescriptorSets`).
    [[nodiscard( "Const getter" )]]
    auto descriptor_set( ) const -> vk::DescriptorSet;

    [[nodiscard( "Const getter" )]]
    auto pipeline_layout( ) const -> PipelineLayout const&;

private:
    /// \brief The parts of the shader binding table, as `traceRaysKHR` wants them.
    struct ShaderBindingTableRegions
    {
        vk::StridedDeviceAddressRegionKHR ray_generation = { };
        vk::StridedDeviceAddressRegionKHR miss           = { };
        vk::StridedDeviceAddressRegionKHR hit            = { };
    };

    RayTracingPipeline(
        RayTracingFunctions const&  functions,
        std::vector< ShaderModule > shader_modules,
        DescriptorSetLayout         descriptor_set_layout,
        DescriptorSets              descriptor_sets,
        PipelineLayout              pipeline_layout,
        vk::UniquePipeline          pipeline,
        objs::VulkanBuffer          shader_binding_table,
        ShaderBindingTableRegions   regions
    );

    RayTracingFunctions functions_;

    // Declared in dependency order, so they are destroyed in reverse.
    std::vector< ShaderModule > shader_modules_;
    DescriptorSetLayout         descriptor_set_layout_;
    DescriptorSets              descriptor_sets_;
    PipelineLayout              pipeline_layout_;
    vk::UniquePipeline          pipeline_;
    objs::VulkanBuffer          shader_binding_table_;
    ShaderBindingTableRegions   regions_;
};

} // namespace ltb::vlk
