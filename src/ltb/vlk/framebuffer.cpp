// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/framebuffer.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device.hpp"
#include "ltb/vlk/render_pass.hpp"

// external
#include <spdlog/spdlog.h>

namespace ltb::vlk
{

Framebuffer::Framebuffer( FramebufferSettings settings, vk::UniqueFramebuffer framebuffer )
    : settings_( std::move( settings ) )
    , framebuffer_( std::move( framebuffer ) )
{
}

auto Framebuffer::create(
    Device const&       device,
    RenderPass const&   render_pass,
    FramebufferSettings settings
) -> utils::Result< Framebuffer >
{

    auto const framebuffer_info = vk::FramebufferCreateInfo{ }
                                      .setRenderPass( render_pass.get( ) )
                                      .setAttachments( settings.attachments )
                                      .setWidth( settings.extent.width )
                                      .setHeight( settings.extent.height )
                                      .setLayers( settings.layers );

    VK_CHECK( auto framebuffer, device.get( ).createFramebufferUnique( framebuffer_info ) );
    spdlog::debug( "vk::createFramebufferUnique()" );

    return Framebuffer{
        std::move( settings ),
        std::move( framebuffer ),
    };
}

auto Framebuffer::get( ) const -> vk::Framebuffer const&
{
    return framebuffer_.get( );
}

auto Framebuffer::get( ) -> vk::Framebuffer&
{
    return framebuffer_.get( );
}

auto Framebuffer::settings( ) const -> FramebufferSettings const&
{
    return settings_;
}

} // namespace ltb::vlk
