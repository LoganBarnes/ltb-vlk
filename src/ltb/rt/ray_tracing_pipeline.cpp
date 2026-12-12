// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/rt/ray_tracing_pipeline.hpp"

// project
#include "alignment.hpp"
#include "ltb/vlk/buffer_utils.hpp"
#include "ltb/vlk/check.hpp"

// external
#include <spdlog/spdlog.h>

// standard
#include <algorithm>
#include <array>
#include <cstring>
#include <iterator>
#include <ranges>
#include <utility>

namespace ltb::vlk
{
namespace
{

struct WithStage
{
    vk::ShaderStageFlagBits stage;

    auto operator( )( ShaderModuleSettings settings ) const -> ShaderModuleSettings
    {
        settings.stage = stage;
        return settings;
    }
};

/// \brief A group for a ray generation or miss shader.
auto general_group( uint32 const shader_index ) -> vk::RayTracingShaderGroupCreateInfoKHR
{
    return vk::RayTracingShaderGroupCreateInfoKHR{ }
        .setType( vk::RayTracingShaderGroupTypeKHR::eGeneral )
        .setGeneralShader( shader_index )
        .setClosestHitShader( vk::ShaderUnusedKHR )
        .setAnyHitShader( vk::ShaderUnusedKHR )
        .setIntersectionShader( vk::ShaderUnusedKHR );
}

/// \brief A group for the shaders that run when a ray hits a triangle.
auto triangles_hit_group( uint32 const closest_hit_shader_index )
    -> vk::RayTracingShaderGroupCreateInfoKHR
{
    return vk::RayTracingShaderGroupCreateInfoKHR{ }
        .setType( vk::RayTracingShaderGroupTypeKHR::eTrianglesHitGroup )
        .setGeneralShader( vk::ShaderUnusedKHR )
        .setClosestHitShader( closest_hit_shader_index )
        .setAnyHitShader( vk::ShaderUnusedKHR )
        .setIntersectionShader( vk::ShaderUnusedKHR );
}

auto make_region(
    vk::DeviceAddress const table_address,
    MemoryRange const&      range,
    vk::DeviceSize const    stride
) -> vk::StridedDeviceAddressRegionKHR
{
    return vk::StridedDeviceAddressRegionKHR{ }
        .setDeviceAddress( table_address + range.offset )
        .setStride( stride )
        .setSize( range.size );
}

} // namespace

auto compute_shader_binding_table_layout(
    ShaderGroupHandleSizes const& sizes,
    uint32 const                  miss_count,
    uint32 const                  hit_count
) -> ShaderBindingTableLayout
{
    auto layout   = ShaderBindingTableLayout{ };
    layout.stride = align_up( sizes.handle_size, sizes.handle_alignment );

    // The ray generation part holds one handle, and its size has to equal its stride.
    layout.ray_generation = { .size = layout.stride, .offset = 0U };

    layout.miss = {
        .size   = layout.stride * miss_count,
        .offset = align_up( layout.ray_generation.size, sizes.base_alignment ),
    };
    layout.hit = {
        .size   = layout.stride * hit_count,
        .offset = align_up( layout.miss.offset + layout.miss.size, sizes.base_alignment ),
    };
    layout.total_size = layout.hit.offset + layout.hit.size;

    return layout;
}

RayTracingPipeline::RayTracingPipeline(
    RayTracingFunctions const&  functions,
    std::vector< ShaderModule > shader_modules,
    DescriptorSetLayout         descriptor_set_layout,
    DescriptorSets              descriptor_sets,
    PipelineLayout              pipeline_layout,
    vk::UniquePipeline          pipeline,
    objs::VulkanBuffer          shader_binding_table,
    ShaderBindingTableRegions   regions
)
    : functions_( functions )
    , shader_modules_( std::move( shader_modules ) )
    , descriptor_set_layout_( std::move( descriptor_set_layout ) )
    , descriptor_sets_( std::move( descriptor_sets ) )
    , pipeline_layout_( std::move( pipeline_layout ) )
    , pipeline_( std::move( pipeline ) )
    , shader_binding_table_( std::move( shader_binding_table ) )
    , regions_( regions )
{
}

auto RayTracingPipeline::create(
    objs::VulkanGpu const&     gpu,
    RayTracingFunctions const& functions,
    RayTracingPipelineSettings settings
) -> utils::Result< RayTracingPipeline >
{
    LTB_CHECK_VALID(
        !settings.miss.empty( ),
        "RayTracingPipelineSettings::miss needs at least one shader, for rays that hit nothing"
    );
    LTB_CHECK_VALID(
        !settings.closest_hit.empty( ),
        "RayTracingPipelineSettings::closest_hit needs at least one shader, for rays that hit "
        "a triangle"
    );

    auto const& device = gpu.device( );

    auto const properties = device.physical_device( )
                                .get( )
                                .getProperties2<
                                    vk::PhysicalDeviceProperties2,
                                    vk::PhysicalDeviceRayTracingPipelinePropertiesKHR >( )
                                .get< vk::PhysicalDeviceRayTracingPipelinePropertiesKHR >( );

    // Shaders, in the order their groups go in the shader binding table.
    auto const miss_count = static_cast< uint32 >( settings.miss.size( ) );
    auto const hit_count  = static_cast< uint32 >( settings.closest_hit.size( ) );

    auto shader_settings = std::vector< ShaderModuleSettings >{ };
    shader_settings.push_back(
        WithStage{ vk::ShaderStageFlagBits::eRaygenKHR }( std::move( settings.ray_generation ) )
    );
    std::ranges::transform(
        settings.miss,
        std::back_inserter( shader_settings ),
        WithStage{ vk::ShaderStageFlagBits::eMissKHR }
    );
    std::ranges::transform(
        settings.closest_hit,
        std::back_inserter( shader_settings ),
        WithStage{ vk::ShaderStageFlagBits::eClosestHitKHR }
    );

    auto shader_modules = std::vector< ShaderModule >{ };
    for ( auto& module_settings : shader_settings )
    {
        LTB_CHECK(
            auto shader_module,
            ShaderModule::create( device, std::move( module_settings ) )
        );
        shader_modules.push_back( std::move( shader_module ) );
    }

    auto const stages = shader_modules | std::views::transform( GetShaderStageCreateInfo{ } )
                      | std::ranges::to< std::vector >( );

    // One group per shader: ray generation first, then the miss shaders, then the hits.
    auto const group_count = static_cast< uint32 >( stages.size( ) );
    auto       groups      = std::vector< vk::RayTracingShaderGroupCreateInfoKHR >{ };
    for ( auto shader_index = 0U; shader_index < group_count; ++shader_index )
    {
        auto const is_hit = ( shader_index > miss_count );
        groups.push_back(
            is_hit ? triangles_hit_group( shader_index ) : general_group( shader_index )
        );
    }

    LTB_CHECK(
        auto descriptor_set_layout,
        DescriptorSetLayout::
            create( device, { .bindings = std::move( settings.uniform_bindings ) } )
    );
    LTB_CHECK(
        auto descriptor_sets,
        DescriptorSets::create(
            device,
            gpu.descriptor_pool( ),
            { .layouts = { descriptor_set_layout.get( ) } }
        )
    );
    LTB_CHECK(
        auto pipeline_layout,
        PipelineLayout::create(
            device,
            {
                .descriptor_set_layouts = { descriptor_set_layout.get( ) },
                .push_constant_ranges   = std::move( settings.uniform_push_constants ),
            }
        )
    );

    // Only the ray generation shader traces rays.
    constexpr auto max_ray_recursion_depth = 1U;

    auto const pipeline_info = vk::RayTracingPipelineCreateInfoKHR{ }
                                   .setStages( stages )
                                   .setGroups( groups )
                                   .setMaxPipelineRayRecursionDepth( max_ray_recursion_depth )
                                   .setLayout( pipeline_layout.get( ) );

    VK_CHECK(
        auto const vk_pipeline,
        device.get( )
            .createRayTracingPipelineKHR( nullptr, nullptr, pipeline_info, nullptr, functions )
    );
    spdlog::debug( "vk::createRayTracingPipelineKHR()" );
    auto pipeline = vk::UniquePipeline{ vk_pipeline, device.get( ) };

    // The shader binding table: each group's handle, copied to where the layout puts it.
    auto const layout = compute_shader_binding_table_layout(
        {
            .handle_size      = properties.shaderGroupHandleSize,
            .handle_alignment = properties.shaderGroupHandleAlignment,
            .base_alignment   = properties.shaderGroupBaseAlignment,
        },
        miss_count,
        hit_count
    );

    auto const handle_size = std::size_t{ properties.shaderGroupHandleSize };
    auto       handles     = std::vector< uint8 >( handle_size * group_count );
    VK_CHECK( device.get( ).getRayTracingShaderGroupHandlesKHR(
        pipeline.get( ),
        0U,
        group_count,
        handles.size( ),
        handles.data( ),
        functions
    ) );

    // The table's address has to be aligned too, and a buffer's start isn't guaranteed to
    // be, so there is room to move the table forward.
    LTB_CHECK(
        auto shader_binding_table,
        objs::VulkanBuffer::create(
            gpu,
            {
                .layout = { .total_size = layout.total_size + properties.shaderGroupBaseAlignment },
                .buffer_usage       = vk::BufferUsageFlagBits::eShaderBindingTableKHR
                                    | vk::BufferUsageFlagBits::eShaderDeviceAddress,
                .memory_properties  = vk::MemoryPropertyFlagBits::eHostVisible
                                    | vk::MemoryPropertyFlagBits::eHostCoherent,
                .store_mapped_value = true,
            }
        )
    );
    auto const  buffer_address = buffer_device_address( device, shader_binding_table.buffer( ) );
    auto const  table_address  = align_up( buffer_address, properties.shaderGroupBaseAlignment );
    auto* const table_data
        = shader_binding_table.mapped_data( ) + ( table_address - buffer_address );

    auto const group_offsets
        = std::array{ layout.ray_generation.offset, layout.miss.offset, layout.hit.offset };
    auto const group_counts = std::array{ 1U, miss_count, hit_count };

    auto const* next_handle = handles.data( );
    for ( auto kind = 0UZ; kind < group_offsets.size( ); ++kind )
    {
        for ( auto i = 0U; i < group_counts[ kind ]; ++i )
        {
            std::memcpy(
                table_data + group_offsets[ kind ] + ( i * layout.stride ),
                next_handle,
                handle_size
            );
            next_handle += handle_size;
        }
    }

    auto const regions = ShaderBindingTableRegions{
        .ray_generation = make_region( table_address, layout.ray_generation, layout.stride ),
        .miss           = make_region( table_address, layout.miss, layout.stride ),
        .hit            = make_region( table_address, layout.hit, layout.stride ),
    };

    return RayTracingPipeline{
        functions,
        std::move( shader_modules ),
        std::move( descriptor_set_layout ),
        std::move( descriptor_sets ),
        std::move( pipeline_layout ),
        std::move( pipeline ),
        std::move( shader_binding_table ),
        regions,
    };
}

auto RayTracingPipeline::bind( vk::CommandBuffer const& command_buffer ) const -> void
{
    constexpr auto bind_point = vk::PipelineBindPoint::eRayTracingKHR;
    constexpr auto first_set  = 0U;

    command_buffer.bindPipeline( bind_point, pipeline_.get( ) );
    command_buffer.bindDescriptorSets(
        bind_point,
        pipeline_layout_.get( ),
        first_set,
        this->descriptor_set( ),
        { }
    );
}

auto RayTracingPipeline::trace_rays(
    vk::CommandBuffer const& command_buffer,
    vk::Extent2D const       extent
) const -> void
{
    constexpr auto no_callable_shaders = vk::StridedDeviceAddressRegionKHR{ };
    constexpr auto depth               = 1U;

    command_buffer.traceRaysKHR(
        regions_.ray_generation,
        regions_.miss,
        regions_.hit,
        no_callable_shaders,
        extent.width,
        extent.height,
        depth,
        functions_
    );
}

auto RayTracingPipeline::descriptor_set( ) const -> vk::DescriptorSet
{
    return descriptor_sets_.get( ).front( );
}

auto RayTracingPipeline::pipeline_layout( ) const -> PipelineLayout const&
{
    return pipeline_layout_;
}

} // namespace ltb::vlk
