// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/objs/vulkan_presentation.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device.hpp"
#include "ltb/vlk/device_memory_utils.hpp"
#include "ltb/vlk/graphics_pipeline.hpp"
#include "ltb/vlk/physical_device.hpp"
#include "ltb/vlk/surface.hpp"

// external
#include <spdlog/spdlog.h>

namespace ltb::vlk::objs
{

RenderPassScope::RenderPassScope( vk::CommandBuffer const command_buffer )
    : command_buffer_( command_buffer )
{
}

RenderPassScope::RenderPassScope( RenderPassScope&& other ) noexcept
    : command_buffer_( std::exchange( other.command_buffer_, nullptr ) )
{
}

auto RenderPassScope::operator=( RenderPassScope&& other ) noexcept -> RenderPassScope&
{
    if ( this != &other )
    {
        if ( command_buffer_ )
        {
            command_buffer_.endRenderPass( );
        }
        command_buffer_ = std::exchange( other.command_buffer_, nullptr );
    }
    return *this;
}

RenderPassScope::~RenderPassScope( )
{
    if ( command_buffer_ )
    {
        command_buffer_.endRenderPass( );
    }
}

VulkanPresentation::VulkanPresentation( RenderPass render_pass, Targets targets )
    : render_pass_( std::move( render_pass ) )
    , targets_( std::move( targets ) )
{
}

auto VulkanPresentation::create( VulkanGpu const& gpu, VulkanPresentationSettings settings )
    -> utils::Result< VulkanPresentation >
{
    LTB_CHECK_VALID( gpu.has_surface( ), "presentation needs a GPU created with a window" );

    if ( ExtentMode::FromSurface == settings.extent_mode )
    {
        settings.swapchain.extent = gpu.surface( ).framebuffer_size( );
    }

    LTB_CHECK(
        auto swapchain,
        Swapchain::create( gpu.device( ), gpu.surface( ), std::move( settings.swapchain ) )
    );
    LTB_CHECK(
        auto render_pass,
        RenderPass::create( gpu.device( ), std::move( settings.render_pass ), &swapchain )
    );
    LTB_CHECK( auto targets, create_targets( gpu, std::move( swapchain ), render_pass ) );

    return VulkanPresentation{ std::move( render_pass ), std::move( targets ) };
}

auto VulkanPresentation::rebuild( VulkanGpu const& gpu, VulkanPresentationRebuildSettings settings )
    -> utils::Result< void >
{
    auto swapchain_settings = settings.swapchain.value_or( targets_.swapchain.settings( ) );

    if ( ExtentMode::FromSurface == settings.extent_mode )
    {
        swapchain_settings.extent = gpu.surface( ).framebuffer_size( );
    }

    // A minimized window has a 0x0 extent. Keep the current swapchain (and everything built
    // on it) until the window has a real size again, since a 0x0 swapchain can't be created.
    if ( ( 0U == swapchain_settings.extent.width ) || ( 0U == swapchain_settings.extent.height ) )
    {
        return utils::success( );
    }

    if ( ( Rebuild::IfSizeChanged == settings.rebuild )
         && ( swapchain_settings.extent == targets_.swapchain.settings( ).extent ) )
    {
        return utils::success( );
    }

    VK_CHECK( gpu.device( ).get( ).waitIdle( ) );
    spdlog::debug( "{}", __FUNCTION__ );

    LTB_CHECK(
        auto swapchain,
        Swapchain::create(
            gpu.device( ),
            gpu.surface( ),
            std::move( swapchain_settings ),
            &targets_.swapchain
        )
    );
    LTB_CHECK( auto targets, create_targets( gpu, std::move( swapchain ), render_pass_ ) );

    // The old targets are destroyed here, in reverse dependency order.
    auto const old_targets = std::exchange( targets_, std::move( targets ) );
    utils::ignore( old_targets );

    return utils::success( );
}

auto VulkanPresentation::begin_render_pass( BeginRenderPassSettings const& settings )
    -> utils::Result< RenderPassScope >
{
    LTB_CHECK_VALID(
        settings.image_index < targets_.framebuffers.size( ),
        "BeginRenderPassSettings::image_index has to be the swapchain image index of the "
        "current frame (FrameInfo::image_index)"
    );
    auto& framebuffer = targets_.framebuffers[ settings.image_index ];

    auto clear_values = std::vector{
        vk::ClearValue{ }.setColor( {
            settings.color_clear_value.r,
            settings.color_clear_value.g,
            settings.color_clear_value.b,
            settings.color_clear_value.a,
        } ),
    };
    if ( targets_.depth_image_view.has_value( ) )
    {
        clear_values.push_back(
            vk::ClearValue{ }.setDepthStencil( {
                settings.depth_clear_value,
                0U,
            } )
        );
    }

    auto const default_render_area
        = vk::Rect2D{ }.setExtent( targets_.swapchain.settings( ).extent );
    auto const render_area = settings.render_area.value_or( default_render_area );

    auto const render_pass_info = vk::RenderPassBeginInfo{ }
                                      .setRenderPass( render_pass_.get( ) )
                                      .setFramebuffer( framebuffer.get( ) )
                                      .setRenderArea( render_area )
                                      .setClearValues( clear_values );
    settings.command_buffer.beginRenderPass( render_pass_info, vk::SubpassContents::eInline );

    auto const default_viewport
        = vk::Viewport{ }
              .setX( 0.0F )
              .setY( 0.0F )
              .setWidth( static_cast< float32 >( targets_.swapchain.settings( ).extent.width ) )
              .setHeight( static_cast< float32 >( targets_.swapchain.settings( ).extent.height ) )
              .setMinDepth( 0.0F )
              .setMaxDepth( 1.0F );

    auto const     viewport             = settings.viewport.value_or( default_viewport );
    auto const     viewports            = std::vector{ viewport };
    constexpr auto first_viewport_index = 0UL;
    settings.command_buffer.setViewport( first_viewport_index, viewports );

    auto const default_scissor
        = vk::Rect2D{ }.setOffset( { 0, 0 } ).setExtent( targets_.swapchain.settings( ).extent );

    auto const     scissor             = settings.scissor.value_or( default_scissor );
    auto const     scissors            = std::vector{ scissor };
    constexpr auto first_scissor_index = 0UL;
    settings.command_buffer.setScissor( first_scissor_index, scissors );

    return RenderPassScope{ settings.command_buffer };
}

auto VulkanPresentation::swapchain( ) const -> Swapchain const&
{
    return targets_.swapchain;
}

auto VulkanPresentation::swapchain( ) -> Swapchain&
{
    return targets_.swapchain;
}

auto VulkanPresentation::swapchain_image_views( ) const -> std::vector< ImageView > const&
{
    return targets_.swapchain_image_views;
}

auto VulkanPresentation::render_pass( ) const -> RenderPass const&
{
    return render_pass_;
}

auto VulkanPresentation::render_pass( ) -> RenderPass&
{
    return render_pass_;
}

auto VulkanPresentation::framebuffers( ) const -> std::vector< Framebuffer > const&
{
    return targets_.framebuffers;
}

auto VulkanPresentation::create_targets(
    VulkanGpu const&  gpu,
    Swapchain         swapchain,
    RenderPass const& render_pass
) -> utils::Result< Targets >
{
    auto const& device = gpu.device( );

    // The swapchain clamps the requested extent to the surface limits.
    auto const extent = swapchain.settings( ).extent;
    spdlog::debug( "{}: {} x {}", __FUNCTION__, extent.width, extent.height );

    auto swapchain_image_views = std::vector< ImageView >{ };
    swapchain_image_views.reserve( swapchain.images( ).size( ) );
    for ( auto const& image : swapchain.images( ) )
    {
        LTB_CHECK(
            auto image_view,
            ImageView::create( device, { .image = image, .format = swapchain.image_format( ) } )
        );
        swapchain_image_views.push_back( std::move( image_view ) );
    }

    auto depth_image      = std::optional< VulkanImage >{ };
    auto depth_image_view = std::optional< ImageView >{ };

    auto const depth_format = render_pass.settings( ).depth_attachment_format;
    if ( vk::Format::eUndefined != depth_format )
    {
        LTB_CHECK(
            depth_image,
            VulkanImage::create(
                gpu,
                {
                    .image = {
                        .extent = { extent.width, extent.height, 1 },
                        .format = depth_format,
                        .usage  = vk::ImageUsageFlagBits::eDepthStencilAttachment,
                    },
                    .memory_properties = vk::MemoryPropertyFlagBits::eDeviceLocal,
                }
            )
        );
        LTB_CHECK(
            depth_image_view,
            ImageView::create(
                device,
                {
                    .image       = depth_image->image( ).get( ),
                    .format      = depth_format,
                    .aspect_mask = vk::ImageAspectFlagBits::eDepth,
                }
            )
        );
    }

    auto framebuffers = std::vector< Framebuffer >{ };
    framebuffers.reserve( swapchain_image_views.size( ) );
    for ( auto const& image_view : swapchain_image_views )
    {
        auto attachments = std::vector{ image_view.get( ) };
        if ( depth_image_view.has_value( ) )
        {
            attachments.push_back( depth_image_view->get( ) );
        }
        LTB_CHECK(
            auto framebuffer,
            Framebuffer::create(
                device,
                render_pass,
                { .attachments = std::move( attachments ), .extent = extent, .layers = 1U }
            )
        );
        framebuffers.push_back( std::move( framebuffer ) );
    }

    return Targets{
        std::move( swapchain ),
        std::move( swapchain_image_views ),
        std::move( depth_image ),
        std::move( depth_image_view ),
        std::move( framebuffers ),
    };
}

} // namespace ltb::vlk::objs
