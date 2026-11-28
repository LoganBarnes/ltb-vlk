// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/utils/result.hpp"
#include "ltb/vlk/fwd.hpp"
#include "ltb/vlk/queue_types.hpp"
#include "ltb/vlk/vulkan.hpp"

namespace ltb::vlk
{

struct CommandPoolSettings
{
    QueueType                  queue_type = QueueType::Graphics;
    vk::CommandPoolCreateFlags flags      = vk::CommandPoolCreateFlagBits::eResetCommandBuffer;
};

class CommandPool
{
public:
    static auto create( Device const& device, CommandPoolSettings settings = { } )
        -> utils::Result< CommandPool >;

    [[nodiscard( "Const getter" )]]
    auto get( ) const -> vk::CommandPool const&;
    auto get( ) -> vk::CommandPool&;

private:
    CommandPool( CommandPoolSettings settings, vk::UniqueCommandPool command_pool );

    CommandPoolSettings   settings_;
    vk::UniqueCommandPool command_pool_;
};

} // namespace ltb::vlk
