// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/utils/result.hpp"
#include "ltb/utils/types.hpp"
#include "ltb/vlk/fwd.hpp"
#include "ltb/vlk/vulkan.hpp"

namespace ltb::vlk
{

struct FramebufferSettings
{
    std::vector< vk::ImageView > attachments = { };
    vk::Extent2D                 extent      = { 0, 0 };
    uint32                       layers      = 1U;
};

class Framebuffer
{
public:
    static auto
    create( Device const& device, RenderPass const& render_pass, FramebufferSettings settings )
        -> utils::Result< Framebuffer >;

    [[nodiscard( "Const getter" )]]
    auto get( ) const -> vk::Framebuffer const&;
    auto get( ) -> vk::Framebuffer&;

    [[nodiscard( "Const getter" )]]
    auto settings( ) const -> FramebufferSettings const&;

private:
    Framebuffer( FramebufferSettings settings, vk::UniqueFramebuffer framebuffer );

    FramebufferSettings   settings_;
    vk::UniqueFramebuffer framebuffer_;
};

} // namespace ltb::vlk
