// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/fence.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device.hpp"

// external
#include <spdlog/spdlog.h>

namespace ltb::vlk
{

Fence::Fence( FenceSettings settings, vk::UniqueFence fence )
    : settings_( std::move( settings ) )
    , fence_( std::move( fence ) )
{
}

auto Fence::create( Device const& device, FenceSettings const settings ) -> utils::Result< Fence >
{

    auto const fence_info = vk::FenceCreateInfo{ }.setFlags( settings.flags );

    VK_CHECK( auto fence, device.get( ).createFenceUnique( fence_info ) );
    spdlog::debug( "vk::createFenceUnique()" );

    return Fence{
        settings,
        std::move( fence ),
    };
}

auto Fence::get( ) const -> vk::Fence const&
{
    return fence_.get( );
}

auto Fence::get( ) -> vk::Fence&
{
    return fence_.get( );
}

} // namespace ltb::vlk
