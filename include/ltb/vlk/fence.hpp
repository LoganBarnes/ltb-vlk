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

struct FenceSettings
{
    vk::FenceCreateFlags flags = vk::FenceCreateFlagBits::eSignaled;
};

class Fence
{
public:
    static auto create( Device const& device, FenceSettings settings = { } )
        -> utils::Result< Fence >;

    [[nodiscard( "Const getter" )]]
    auto get( ) const -> vk::Fence const&;
    auto get( ) -> vk::Fence&;

private:
    Fence( FenceSettings settings, vk::UniqueFence fence );

    FenceSettings   settings_;
    vk::UniqueFence fence_;
};

} // namespace ltb::vlk
