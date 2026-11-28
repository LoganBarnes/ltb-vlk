// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/utils/result.hpp"
#include "ltb/vlk/fwd.hpp"
#include "ltb/vlk/vulkan.hpp"

namespace ltb::vlk
{

struct DescriptorSetLayoutSettings
{
    std::vector< vk::DescriptorSetLayoutBinding > bindings = { };
};

class DescriptorSetLayout
{
public:
    static auto create( Device const& device, DescriptorSetLayoutSettings settings )
        -> utils::Result< DescriptorSetLayout >;

    [[nodiscard( "Const getter" )]]
    auto get( ) const -> vk::DescriptorSetLayout const&;
    auto get( ) -> vk::DescriptorSetLayout&;

private:
    DescriptorSetLayout(
        DescriptorSetLayoutSettings   settings,
        vk::UniqueDescriptorSetLayout descriptor_set_layout
    );

    DescriptorSetLayoutSettings   settings_;
    vk::UniqueDescriptorSetLayout descriptor_set_layout_;
};

} // namespace ltb::vlk
