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

struct CommandBufferSettings
{
    vk::CommandBufferLevel level = vk::CommandBufferLevel::ePrimary;
};

class CommandBuffer
{
public:
    static auto create(
        Device const&         device,
        CommandPool const&    command_pool,
        CommandBufferSettings settings = { }
    ) -> utils::Result< CommandBuffer >;

    [[nodiscard( "Const getter" )]]
    auto get( ) const -> vk::CommandBuffer const&;
    auto get( ) -> vk::CommandBuffer&;

private:
    CommandBuffer( CommandBufferSettings settings, vk::UniqueCommandBuffer command_buffer );

    CommandBufferSettings   settings_;
    vk::UniqueCommandBuffer command_buffer_;
};

} // namespace ltb::vlk
