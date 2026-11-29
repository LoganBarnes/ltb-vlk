// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/vlk/gpu_commands.hpp"
#include "ltb/vlk/objs/vulkan_graphics_pipeline.hpp"

namespace ltb::vlk
{

/// \brief A pipeline that fills the viewport with the color in a uniform buffer (binding
///        0 of its one descriptor set layout). Draw 3 vertices, without a vertex buffer.
inline auto solid_color_pipeline_settings( uint32 const descriptor_set_count )
    -> objs::VulkanGraphicsPipelineSettings
{
    auto pipeline = GraphicsPipelineSettings{ };
    pipeline.rasterizer.setCullMode( vk::CullModeFlagBits::eNone );
    pipeline.depth_stencil = std::nullopt;

    return {
        .shader_modules = {
            {
                .spirv_file = test_spirv_file( "fullscreen.vert" ),
                .stage      = vk::ShaderStageFlagBits::eVertex,
            },
            {
                .spirv_file = test_spirv_file( "solid_color.frag" ),
                .stage      = vk::ShaderStageFlagBits::eFragment,
            },
        },
        .descriptor_set_count = descriptor_set_count,
        .uniform_binding_sets = { {
            vk::DescriptorSetLayoutBinding{ }
                .setBinding( 0U )
                .setDescriptorType( vk::DescriptorType::eUniformBuffer )
                .setDescriptorCount( 1U )
                .setStageFlags( vk::ShaderStageFlagBits::eFragment ),
        } },
        .pipeline = std::move( pipeline ),
    };
}

} // namespace ltb::vlk
