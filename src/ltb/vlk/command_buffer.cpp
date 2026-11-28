// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/command_buffer.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/command_pool.hpp"
#include "ltb/vlk/device.hpp"

// external
#include <spdlog/spdlog.h>

namespace ltb::vlk
{

CommandBuffer::CommandBuffer(
    CommandBufferSettings   settings,
    vk::UniqueCommandBuffer command_buffer
)
    : settings_( std::move( settings ) )
    , command_buffer_( std::move( command_buffer ) )
{
}

auto CommandBuffer::create(
    Device const&               device,
    CommandPool const&          command_pool,
    CommandBufferSettings const settings
) -> utils::Result< CommandBuffer >
{

    auto const command_buffer_info = vk::CommandBufferAllocateInfo{ }
                                         .setCommandPool( command_pool.get( ) )
                                         .setLevel( settings.level )
                                         .setCommandBufferCount( 1U );
    VK_CHECK(
        auto command_buffers,
        device.get( ).allocateCommandBuffersUnique( command_buffer_info )
    );
    spdlog::debug( "vk::createCommandBufferUnique()" );

    return CommandBuffer{
        settings,
        std::move( command_buffers.front( ) ),
    };
}

auto CommandBuffer::get( ) const -> vk::CommandBuffer const&
{
    return command_buffer_.get( );
}

auto CommandBuffer::get( ) -> vk::CommandBuffer&
{
    return command_buffer_.get( );
}

} // namespace ltb::vlk
