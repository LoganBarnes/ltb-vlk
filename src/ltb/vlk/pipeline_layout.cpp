// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/pipeline_layout.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device.hpp"

// external
#include <spdlog/spdlog.h>

namespace ltb::vlk
{

PipelineLayout::PipelineLayout(
    PipelineLayoutSettings   settings,
    vk::UniquePipelineLayout pipeline_layout
)
    : settings_( std::move( settings ) )
    , pipeline_layout_( std::move( pipeline_layout ) )
{
}

auto PipelineLayout::create( Device const& device, PipelineLayoutSettings settings )
    -> utils::Result< PipelineLayout >
{

    auto const pipeline_layout_info = vk::PipelineLayoutCreateInfo{ }
                                          .setSetLayouts( settings.descriptor_set_layouts )
                                          .setPushConstantRanges( settings.push_constant_ranges );
    VK_CHECK(
        auto pipeline_layout,
        device.get( ).createPipelineLayoutUnique( pipeline_layout_info )
    );
    spdlog::debug( "vk::createPipelineLayout()" );

    return PipelineLayout{
        std::move( settings ),
        std::move( pipeline_layout ),
    };
}

auto PipelineLayout::get( ) const -> vk::PipelineLayout const&
{
    return pipeline_layout_.get( );
}

auto PipelineLayout::get( ) -> vk::PipelineLayout&
{
    return pipeline_layout_.get( );
}

} // namespace ltb::vlk
