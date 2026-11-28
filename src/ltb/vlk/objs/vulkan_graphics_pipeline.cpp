// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/objs/vulkan_graphics_pipeline.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/objs/frame_info.hpp"
#include "ltb/vlk/vector_utils.hpp"

// external
#include <spdlog/spdlog.h>

// standard
#include <ranges>

namespace ltb::vlk::objs
{

VulkanGraphicsPipeline::VulkanGraphicsPipeline(
    std::vector< ShaderModule >        shader_modules,
    std::vector< DescriptorSetLayout > descriptor_set_layouts,
    std::vector< DescriptorSets >      descriptor_sets,
    PipelineLayout                     pipeline_layout,
    GraphicsPipeline                   pipeline
)
    : shader_modules_( std::move( shader_modules ) )
    , descriptor_set_layouts_( std::move( descriptor_set_layouts ) )
    , descriptor_sets_( std::move( descriptor_sets ) )
    , pipeline_layout_( std::move( pipeline_layout ) )
    , pipeline_( std::move( pipeline ) )
{
}

auto VulkanGraphicsPipeline::create(
    VulkanGpu const&               gpu,
    VulkanPresentation const&      presentation,
    VulkanGraphicsPipelineSettings settings
) -> utils::Result< VulkanGraphicsPipeline >
{
    return VulkanGraphicsPipeline::
        create( gpu, presentation.render_pass( ), std::move( settings ) );
}

auto VulkanGraphicsPipeline::create(
    VulkanGpu const&               gpu,
    RenderPass const&              render_pass,
    VulkanGraphicsPipelineSettings settings
) -> utils::Result< VulkanGraphicsPipeline >
{
    LTB_CHECK_VALID(
        !settings.shader_modules.empty( ),
        "VulkanGraphicsPipelineSettings::shader_modules needs at least one shader"
    );
    LTB_CHECK_VALID(
        settings.descriptor_set_count > 0U,
        "VulkanGraphicsPipelineSettings::descriptor_set_count has to be at least 1 (usually "
        "the number of frames in flight)"
    );

    auto const& device = gpu.device( );

    auto shader_modules = std::vector< ShaderModule >{ };
    shader_modules.reserve( settings.shader_modules.size( ) );
    for ( auto& shader_module_settings : settings.shader_modules )
    {
        LTB_CHECK(
            auto shader_module,
            ShaderModule::create( device, std::move( shader_module_settings ) )
        );
        shader_modules.push_back( std::move( shader_module ) );
    }

    auto descriptor_set_layouts = std::vector< DescriptorSetLayout >{ };
    auto descriptor_sets        = std::vector< DescriptorSets >{ };
    descriptor_set_layouts.reserve( settings.uniform_binding_sets.size( ) );
    descriptor_sets.reserve( settings.uniform_binding_sets.size( ) );
    for ( auto& bindings : settings.uniform_binding_sets )
    {
        LTB_CHECK(
            auto layout,
            DescriptorSetLayout::create( device, { .bindings = std::move( bindings ) } )
        );
        LTB_CHECK(
            auto sets,
            DescriptorSets::create(
                device,
                gpu.descriptor_pool( ),
                { .layouts = { settings.descriptor_set_count, layout.get( ) } }
            )
        );
        descriptor_set_layouts.push_back( std::move( layout ) );
        descriptor_sets.push_back( std::move( sets ) );
    }

    LTB_CHECK(
        auto pipeline_layout,
        PipelineLayout::create(
            device,
            {
                .descriptor_set_layouts = descriptor_set_layouts | std::views::transform( Get{ } )
                                        | std::ranges::to< std::vector >( ),
                .push_constant_ranges   = std::move( settings.uniform_push_constants ),
            }
        )
    );

    LTB_CHECK(
        auto pipeline,
        GraphicsPipeline::create(
            device,
            render_pass,
            shader_modules,
            pipeline_layout,
            std::move( settings.pipeline )
        )
    );

    return VulkanGraphicsPipeline{
        std::move( shader_modules ),
        std::move( descriptor_set_layouts ),
        std::move( descriptor_sets ),
        std::move( pipeline_layout ),
        std::move( pipeline ),
    };
}

auto VulkanGraphicsPipeline::bind( vk::CommandBuffer const& command_buffer ) -> void
{
    command_buffer.bindPipeline( vk::PipelineBindPoint::eGraphics, pipeline_.get( ) );
}

auto VulkanGraphicsPipeline::bind_descriptor_sets( FrameInfo const& frame ) -> utils::Result< void >
{
    auto first_set = 0U;
    for ( auto& descriptor_sets : descriptor_sets_ )
    {
        auto const descriptors = descriptor_sets.get( );
        LTB_CHECK_VALID( frame.frame_index < descriptors.size( ) );

        constexpr auto bind_point = vk::PipelineBindPoint::eGraphics;
        frame.command_buffer.bindDescriptorSets(
            bind_point,
            pipeline_layout_.get( ),
            first_set,
            descriptors[ frame.frame_index ],
            { }
        );
        ++first_set;
    }

    return utils::success( );
}

auto VulkanGraphicsPipeline::shader_modules( ) const -> std::vector< ShaderModule > const&
{
    return shader_modules_;
}

auto VulkanGraphicsPipeline::shader_modules( ) -> std::vector< ShaderModule >&
{
    return shader_modules_;
}

auto VulkanGraphicsPipeline::descriptor_set_layouts( ) const
    -> std::vector< DescriptorSetLayout > const&
{
    return descriptor_set_layouts_;
}

auto VulkanGraphicsPipeline::descriptor_set_layouts( ) -> std::vector< DescriptorSetLayout >&
{
    return descriptor_set_layouts_;
}

auto VulkanGraphicsPipeline::descriptor_sets( ) const -> std::vector< DescriptorSets > const&
{
    return descriptor_sets_;
}

auto VulkanGraphicsPipeline::descriptor_sets( ) -> std::vector< DescriptorSets >&
{
    return descriptor_sets_;
}

auto VulkanGraphicsPipeline::pipeline_layout( ) const -> PipelineLayout const&
{
    return pipeline_layout_;
}

auto VulkanGraphicsPipeline::pipeline_layout( ) -> PipelineLayout&
{
    return pipeline_layout_;
}

auto VulkanGraphicsPipeline::pipeline( ) const -> GraphicsPipeline const&
{
    return pipeline_;
}

auto VulkanGraphicsPipeline::pipeline( ) -> GraphicsPipeline&
{
    return pipeline_;
}

} // namespace ltb::vlk::objs
