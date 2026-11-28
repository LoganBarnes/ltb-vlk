// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/descriptor_set_layout.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device.hpp"

// external
#include <spdlog/spdlog.h>

namespace ltb::vlk
{

DescriptorSetLayout::DescriptorSetLayout(
    DescriptorSetLayoutSettings   settings,
    vk::UniqueDescriptorSetLayout descriptor_set_layout
)
    : settings_( std::move( settings ) )
    , descriptor_set_layout_( std::move( descriptor_set_layout ) )
{
}

auto DescriptorSetLayout::create( Device const& device, DescriptorSetLayoutSettings settings )
    -> utils::Result< DescriptorSetLayout >
{

    auto const create_info = vk::DescriptorSetLayoutCreateInfo{ }.setBindings( settings.bindings );

    VK_CHECK(
        auto descriptor_set_layout,
        device.get( ).createDescriptorSetLayoutUnique( create_info )
    );
    spdlog::debug( "vk::createDescriptorSetLayoutUnique()" );

    return DescriptorSetLayout{
        std::move( settings ),
        std::move( descriptor_set_layout ),
    };
}

auto DescriptorSetLayout::get( ) const -> vk::DescriptorSetLayout const&
{
    return descriptor_set_layout_.get( );
}

auto DescriptorSetLayout::get( ) -> vk::DescriptorSetLayout&
{
    return descriptor_set_layout_.get( );
}

} // namespace ltb::vlk
