// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/graphics_pipeline.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device.hpp"
#include "ltb/vlk/pipeline_layout.hpp"
#include "ltb/vlk/render_pass.hpp"
#include "ltb/vlk/shader_module.hpp"

// external
#include <spdlog/spdlog.h>

// standard
#include <ranges>

namespace ltb::vlk
{

GraphicsPipeline::GraphicsPipeline( GraphicsPipelineSettings settings, vk::UniquePipeline pipeline )
    : settings_( std::move( settings ) )
    , pipeline_( std::move( pipeline ) )
{
}

auto GraphicsPipeline::create(
    Device const&                      device,
    RenderPass const&                  render_pass,
    std::vector< ShaderModule > const& shader_modules,
    PipelineLayout const&              pipeline_layout,
    GraphicsPipelineSettings           settings
) -> utils::Result< GraphicsPipeline >
{

    if ( settings.viewport_state
         && ( ( !settings.viewports.empty( ) ) || ( !settings.scissors.empty( ) ) ) )
    {
        return LTB_MAKE_UNEXPECTED_ERROR(
            "viewport_state should not be used when viewports "
            "and scissors are provided. Use one or the other."
        );
    }

    auto const shader_stages = shader_modules | std::views::transform( GetShaderStageCreateInfo{ } )
                             | std::ranges::to< std::vector >( );

    auto const vertex_input_info
        = vk::PipelineVertexInputStateCreateInfo{ }
              .setVertexBindingDescriptions( settings.vertex_bindings )
              .setVertexAttributeDescriptions( settings.vertex_attributes );

    auto const input_assembly
        = vk::PipelineInputAssemblyStateCreateInfo{ }
              .setTopology( settings.primitive_topology )
              .setPrimitiveRestartEnable( settings.primitive_restart_enabled );

    auto const viewport_state = settings.viewport_state.value_or(
        vk::PipelineViewportStateCreateInfo{ }
            .setViewports( settings.viewports )
            .setScissors( settings.scissors )
    );

    // The number of blend states must match the subpass's color attachment count (zero for
    // depth-only passes, more for multiple render targets).
    constexpr auto subpass_index = 0U;
    auto const&    subpasses     = render_pass.settings( ).subpasses;
    LTB_CHECK_VALID( subpass_index < subpasses.size( ) );
    auto const color_attachment_count = subpasses[ subpass_index ].colorAttachmentCount;

    auto const default_blend_attachment
        = vk::PipelineColorBlendAttachmentState{ }
              .setColorWriteMask(
                  vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG
                  | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA
              )
              .setBlendEnable( settings.alpha_blending )
              .setSrcColorBlendFactor( vk::BlendFactor::eSrcAlpha )
              .setDstColorBlendFactor( vk::BlendFactor::eOneMinusSrcAlpha )
              .setColorBlendOp( vk::BlendOp::eAdd )
              .setSrcAlphaBlendFactor( vk::BlendFactor::eOne )
              .setDstAlphaBlendFactor( vk::BlendFactor::eOneMinusSrcAlpha )
              .setAlphaBlendOp( vk::BlendOp::eAdd );

    auto const color_blend_attachments = settings.color_blend_attachments.value_or(
        std::vector( color_attachment_count, default_blend_attachment )
    );
    LTB_CHECK_VALID(
        color_blend_attachments.size( ) == color_attachment_count,
        "need one color blend attachment per color attachment in the subpass"
    );

    auto const color_blending = vk::PipelineColorBlendStateCreateInfo{ }
                                    .setLogicOpEnable( false )
                                    .setLogicOp( vk::LogicOp::eCopy )
                                    .setAttachments( color_blend_attachments )
                                    .setBlendConstants( { 0.0F, 0.0F, 0.0F, 0.0F } );

    auto const dynamic_state
        = vk::PipelineDynamicStateCreateInfo{ }.setDynamicStates( settings.dynamic_states );

    vk::PipelineDepthStencilStateCreateInfo const* depth_stencil_ptr = nullptr;
    if ( settings.depth_stencil )
    {
        depth_stencil_ptr = &settings.depth_stencil.value( );
    }

    vk::PipelineTessellationStateCreateInfo const* tessellation_state_ptr = nullptr;
    if ( settings.tessellation_state.has_value( ) )
    {
        tessellation_state_ptr = &settings.tessellation_state.value( );
    }

    auto const pipeline_infos = std::vector{
        vk::GraphicsPipelineCreateInfo{ }
            .setStages( shader_stages )
            .setPVertexInputState( &vertex_input_info )
            .setPInputAssemblyState( &input_assembly )
            .setPTessellationState( tessellation_state_ptr )
            .setPViewportState( &viewport_state )
            .setPRasterizationState( &settings.rasterizer )
            .setPMultisampleState( &settings.multisampling )
            .setPDepthStencilState( depth_stencil_ptr )
            .setPColorBlendState( &color_blending )
            .setPDynamicState( &dynamic_state )
            .setLayout( pipeline_layout.get( ) )
            .setRenderPass( render_pass.get( ) )
            .setSubpass( subpass_index ),
    };

    VK_CHECK(
        auto pipelines,
        device.get( ).createGraphicsPipelinesUnique( nullptr, pipeline_infos )
    );
    spdlog::debug( "vk::createGraphicsPipelinesUnique()" );

    return GraphicsPipeline{
        std::move( settings ),
        std::move( pipelines.front( ) ),
    };
}

auto GraphicsPipeline::get( ) const -> vk::Pipeline const&
{
    return pipeline_.get( );
}

auto GraphicsPipeline::get( ) -> vk::Pipeline&
{
    return pipeline_.get( );
}

auto GraphicsPipeline::settings( ) const -> GraphicsPipelineSettings const&
{
    return settings_;
}

} // namespace ltb::vlk
