// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/command_pool.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device.hpp"
#include "ltb/vlk/physical_device.hpp"

// external
#include <spdlog/spdlog.h>

namespace ltb::vlk
{

CommandPool::CommandPool( CommandPoolSettings settings, vk::UniqueCommandPool command_pool )
    : settings_( std::move( settings ) )
    , command_pool_( std::move( command_pool ) )
{
}

auto CommandPool::create( Device const& device, CommandPoolSettings const settings )
    -> utils::Result< CommandPool >
{

    LTB_CHECK_VALID(
        device.physical_device( ).queue_families( ).contains( settings.queue_type ),
        "the device wasn't created with the queue type this command pool is for. Add it to "
        "DeviceSettings::queue_flags"
    );
    auto const queue_family_index
        = device.physical_device( ).queue_families( ).at( settings.queue_type );

    auto const command_pool_info = vk::CommandPoolCreateInfo{ }
                                       .setFlags( settings.flags )
                                       .setQueueFamilyIndex( queue_family_index );

    VK_CHECK( auto command_pool, device.get( ).createCommandPoolUnique( command_pool_info ) );
    spdlog::debug( "vk::createCommandPoolUnique()" );

    return CommandPool{
        settings,
        std::move( command_pool ),
    };
}

auto CommandPool::get( ) const -> vk::CommandPool const&
{
    return command_pool_.get( );
}

auto CommandPool::get( ) -> vk::CommandPool&
{
    return command_pool_.get( );
}

} // namespace ltb::vlk
