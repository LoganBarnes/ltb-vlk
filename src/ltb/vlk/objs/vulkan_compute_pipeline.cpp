// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/objs/vulkan_compute_pipeline.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/objs/frame_info.hpp"

// external
#include <spdlog/spdlog.h>

namespace ltb::vlk::objs
{

VulkanComputePipeline::VulkanComputePipeline(
    ShaderModule        shader_module,
    DescriptorSetLayout descriptor_set_layout,
    DescriptorSets      descriptor_sets,
    PipelineLayout      pipeline_layout,
    ComputePipeline     pipeline
)
    : shader_module_( std::move( shader_module ) )
    , descriptor_set_layout_( std::move( descriptor_set_layout ) )
    , descriptor_sets_( std::move( descriptor_sets ) )
    , pipeline_layout_( std::move( pipeline_layout ) )
    , pipeline_( std::move( pipeline ) )
{
}

auto VulkanComputePipeline::create( VulkanGpu const& gpu, VulkanComputePipelineSettings settings )
    -> utils::Result< VulkanComputePipeline >
{
    LTB_CHECK_VALID(
        settings.descriptor_set_count > 0U,
        "VulkanComputePipelineSettings::descriptor_set_count has to be at least 1 (usually "
        "the number of frames in flight)"
    );

    auto const& device = gpu.device( );

    LTB_CHECK(
        auto shader_module,
        ShaderModule::create( device, std::move( settings.shader_module ) )
    );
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
            { .layouts = { settings.descriptor_set_count, descriptor_set_layout.get( ) } }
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
    LTB_CHECK( auto pipeline, ComputePipeline::create( device, shader_module, pipeline_layout ) );

    return VulkanComputePipeline{
        std::move( shader_module ),
        std::move( descriptor_set_layout ),
        std::move( descriptor_sets ),
        std::move( pipeline_layout ),
        std::move( pipeline ),
    };
}

auto VulkanComputePipeline::bind( vk::CommandBuffer const& command_buffer ) -> void
{
    command_buffer.bindPipeline( vk::PipelineBindPoint::eCompute, pipeline_.get( ) );
}

auto VulkanComputePipeline::bind_descriptor_sets( FrameInfo const& frame ) -> utils::Result< void >
{
    auto const descriptor_sets = descriptor_sets_.get( );
    LTB_CHECK_VALID( frame.frame_index < descriptor_sets.size( ) );

    constexpr auto bind_point = vk::PipelineBindPoint::eCompute;
    constexpr auto first_set  = 0U;
    frame.command_buffer.bindDescriptorSets(
        bind_point,
        pipeline_layout_.get( ),
        first_set,
        descriptor_sets[ frame.frame_index ],
        { }
    );

    return utils::success( );
}

auto VulkanComputePipeline::shader_module( ) const -> ShaderModule const&
{
    return shader_module_;
}

auto VulkanComputePipeline::shader_module( ) -> ShaderModule&
{
    return shader_module_;
}

auto VulkanComputePipeline::descriptor_set_layout( ) const -> DescriptorSetLayout const&
{
    return descriptor_set_layout_;
}

auto VulkanComputePipeline::descriptor_set_layout( ) -> DescriptorSetLayout&
{
    return descriptor_set_layout_;
}

auto VulkanComputePipeline::descriptor_sets( ) const -> DescriptorSets const&
{
    return descriptor_sets_;
}

auto VulkanComputePipeline::descriptor_sets( ) -> DescriptorSets&
{
    return descriptor_sets_;
}

auto VulkanComputePipeline::pipeline_layout( ) const -> PipelineLayout const&
{
    return pipeline_layout_;
}

auto VulkanComputePipeline::pipeline_layout( ) -> PipelineLayout&
{
    return pipeline_layout_;
}

auto VulkanComputePipeline::pipeline( ) const -> ComputePipeline const&
{
    return pipeline_;
}

auto VulkanComputePipeline::pipeline( ) -> ComputePipeline&
{
    return pipeline_;
}

} // namespace ltb::vlk::objs
