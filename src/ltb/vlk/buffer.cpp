// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/buffer.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/command_pool.hpp"
#include "ltb/vlk/device.hpp"

// external
#include <spdlog/spdlog.h>

namespace ltb::vlk
{

Buffer::Buffer(
    BufferSettings         settings,
    vk::UniqueBuffer       buffer,
    vk::MemoryRequirements memory_requirements
)
    : settings_( std::move( settings ) )
    , buffer_( std::move( buffer ) )
    , memory_requirements_( std::move( memory_requirements ) )
{
}

auto Buffer::create( Device const& device, BufferSettings settings ) -> utils::Result< Buffer >
{
    LTB_CHECK_VALID(
        ( vk::SharingMode::eConcurrent != settings.sharing_mode )
            || ( settings.queue_family_indices.size( ) > 1U ),
        "concurrent sharing needs at least two queue family indices"
    );

    auto buffer_info = vk::BufferCreateInfo{ }
                           .setSize( settings.size )
                           .setUsage( settings.usage )
                           .setSharingMode( settings.sharing_mode )
                           .setFlags( settings.flags );
    if ( vk::SharingMode::eConcurrent == settings.sharing_mode )
    {
        buffer_info.setQueueFamilyIndices( settings.queue_family_indices );
    }

    VK_CHECK( auto buffer, device.get( ).createBufferUnique( buffer_info ) );
    spdlog::debug( "vk::createBufferUnique()" );

    auto const memory_requirements = device.get( ).getBufferMemoryRequirements( buffer.get( ) );

    return Buffer{
        std::move( settings ),
        std::move( buffer ),
        memory_requirements,
    };
}

auto Buffer::get( ) const -> vk::Buffer const&
{
    return buffer_.get( );
}

auto Buffer::get( ) -> vk::Buffer&
{
    return buffer_.get( );
}

auto Buffer::settings( ) const -> BufferSettings const&
{
    return settings_;
}

auto Buffer::memory_requirements( ) const -> vk::MemoryRequirements const&
{
    return memory_requirements_;
}

} // namespace ltb::vlk
