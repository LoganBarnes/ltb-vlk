// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/compute_pipeline.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device.hpp"
#include "ltb/vlk/pipeline_layout.hpp"
#include "ltb/vlk/shader_module.hpp"

// external
#include <spdlog/spdlog.h>

namespace ltb::vlk
{

ComputePipeline::ComputePipeline( vk::UniquePipeline pipeline )
    : pipeline_( std::move( pipeline ) )
{
}

auto ComputePipeline::create(
    Device const&         device,
    ShaderModule const&   shader_module,
    PipelineLayout const& pipeline_layout
) -> utils::Result< ComputePipeline >
{

    auto const shader_stage_info = shader_module.get_shader_stage_create_info( );

    auto const compute_pipeline_info = vk::ComputePipelineCreateInfo{ }
                                           .setLayout( pipeline_layout.get( ) )
                                           .setStage( shader_stage_info );

    VK_CHECK(
        auto pipeline,
        device.get( ).createComputePipelineUnique( nullptr, compute_pipeline_info )
    );
    spdlog::debug( "vk::createComputePipelineUnique()" );

    return ComputePipeline{
        std::move( pipeline ),
    };
}

auto ComputePipeline::get( ) const -> vk::Pipeline const&
{
    return pipeline_.get( );
}

auto ComputePipeline::get( ) -> vk::Pipeline&
{
    return pipeline_.get( );
}

} // namespace ltb::vlk
