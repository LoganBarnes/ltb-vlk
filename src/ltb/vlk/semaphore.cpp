// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/semaphore.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device.hpp"

// external
#include <spdlog/spdlog.h>

namespace ltb::vlk
{

Semaphore::Semaphore( SemaphoreSettings settings, vk::UniqueSemaphore semaphore )
    : settings_( std::move( settings ) )
    , semaphore_( std::move( semaphore ) )
{
}

auto Semaphore::create( Device const& device, SemaphoreSettings const settings )
    -> utils::Result< Semaphore >
{
    return Semaphore::create( device.get( ), settings );
}

auto Semaphore::create( vk::Device const device, SemaphoreSettings const settings )
    -> utils::Result< Semaphore >
{
    auto const semaphore_info = vk::SemaphoreCreateInfo{ }.setFlags( settings.flags );

    VK_CHECK( auto semaphore, device.createSemaphoreUnique( semaphore_info ) );
    spdlog::debug( "vk::createSemaphoreUnique()" );

    return Semaphore{ settings, std::move( semaphore ) };
}

auto Semaphore::get( ) const -> vk::Semaphore const&
{
    return semaphore_.get( );
}

auto Semaphore::get( ) -> vk::Semaphore&
{
    return semaphore_.get( );
}

} // namespace ltb::vlk
