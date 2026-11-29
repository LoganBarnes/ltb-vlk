// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/vlk/framebuffer.hpp"
#include "ltb/vlk/gpu_commands.hpp"
#include "ltb/vlk/image_view.hpp"
#include "ltb/vlk/objs/vulkan_image.hpp"
#include "ltb/vlk/render_pass.hpp"

// external
#include <glm/ext/vector_uint4_sized.hpp>
#include <glm/glm.hpp>

// standard
#include <cstring>
#include <functional>
#include <vector>

namespace ltb::vlk
{

/// \brief A color image to render into instead of a window, and a buffer that its pixels
///        are copied into so a test can check them.
struct OffscreenTarget
{
    static constexpr auto format = vk::Format::eR8G8B8A8Unorm;

    vk::Extent2D       extent;
    objs::VulkanImage  image;
    ImageView          view;
    RenderPass         render_pass;
    Framebuffer        framebuffer;
    objs::VulkanBuffer pixel_buffer;

    static auto create( objs::VulkanGpu const& gpu, vk::Extent2D const extent )
        -> utils::Result< OffscreenTarget >
    {
        auto const& device = gpu.device( );

        LTB_CHECK(
            auto image,
            objs::VulkanImage::create(
                gpu,
                { .image = {
                      .extent = { extent.width, extent.height, 1U },
                      .format = format,
                      .usage  = vk::ImageUsageFlagBits::eColorAttachment
                              | vk::ImageUsageFlagBits::eTransferSrc,
                  } }
            )
        );
        LTB_CHECK(
            auto view,
            ImageView::create( device, { .image = image.image( ).get( ), .format = format } )
        );

        // The render pass leaves the image ready to be copied into `pixel_buffer`.
        auto render_pass_settings = render_pass_settings_2d( format );
        render_pass_settings.attachments.front( ).setFinalLayout(
            vk::ImageLayout::eTransferSrcOptimal
        );
        render_pass_settings.dependencies.push_back(
            vk::SubpassDependency{ }
                .setSrcSubpass( 0U )
                .setDstSubpass( VK_SUBPASS_EXTERNAL )
                .setSrcStageMask( vk::PipelineStageFlagBits::eColorAttachmentOutput )
                .setSrcAccessMask( vk::AccessFlagBits::eColorAttachmentWrite )
                .setDstStageMask( vk::PipelineStageFlagBits::eTransfer )
                .setDstAccessMask( vk::AccessFlagBits::eTransferRead )
        );
        LTB_CHECK(
            auto render_pass,
            RenderPass::create( device, std::move( render_pass_settings ) )
        );

        LTB_CHECK(
            auto framebuffer,
            Framebuffer::
                create( device, render_pass, { .attachments = { view.get( ) }, .extent = extent } )
        );

        auto const pixel_count = vk::DeviceSize{ extent.width } * extent.height;
        LTB_CHECK(
            auto pixel_buffer,
            create_mapped_buffer(
                gpu,
                pixel_count * sizeof( glm::u8vec4 ),
                vk::BufferUsageFlagBits::eTransferDst
            )
        );

        return OffscreenTarget{
            .extent       = extent,
            .image        = std::move( image ),
            .view         = std::move( view ),
            .render_pass  = std::move( render_pass ),
            .framebuffer  = std::move( framebuffer ),
            .pixel_buffer = std::move( pixel_buffer ),
        };
    }

    /// \brief Clears the image to `clear_color`, calls `draw` inside the render pass (with
    ///        the viewport and scissor covering the image), and returns the pixels, row by
    ///        row.
    template < typename Draw >
    auto render( objs::VulkanGpu const& gpu, glm::vec4 const clear_color, Draw const& draw ) const
        -> utils::Result< std::vector< glm::u8vec4 > >
    {
        LTB_CHECK( run_commands( gpu, RecordRender< Draw >{ *this, clear_color, draw } ) );

        auto pixels = std::vector< glm::u8vec4 >( std::size_t{ extent.width } * extent.height );
        std::memcpy(
            pixels.data( ),
            pixel_buffer.mapped_data( ),
            pixels.size( ) * sizeof( glm::u8vec4 )
        );
        return pixels;
    }

private:
    template < typename Draw >
    struct RecordRender
    {
        OffscreenTarget const& target;
        glm::vec4              clear_color;
        Draw const&            draw;

        auto operator( )( vk::CommandBuffer const& commands ) const -> utils::Result< void >
        {
            auto const area        = vk::Rect2D{ { 0, 0 }, target.extent };
            auto const clear_value = vk::ClearValue{ vk::ClearColorValue{
                clear_color.r,
                clear_color.g,
                clear_color.b,
                clear_color.a,
            } };

            commands.beginRenderPass(
                vk::RenderPassBeginInfo{ }
                    .setRenderPass( target.render_pass.get( ) )
                    .setFramebuffer( target.framebuffer.get( ) )
                    .setRenderArea( area )
                    .setClearValues( clear_value ),
                vk::SubpassContents::eInline
            );
            commands.setViewport(
                0U,
                vk::Viewport{ }
                    .setWidth( static_cast< float32 >( target.extent.width ) )
                    .setHeight( static_cast< float32 >( target.extent.height ) )
                    .setMaxDepth( 1.0F )
            );
            commands.setScissor( 0U, area );

            auto const drawn = std::invoke( draw, commands );
            commands.endRenderPass( );
            LTB_CHECK( drawn );

            commands.copyImageToBuffer(
                target.image.image( ).get( ),
                vk::ImageLayout::eTransferSrcOptimal,
                target.pixel_buffer.buffer( ).get( ),
                vk::BufferImageCopy{ }
                    .setImageSubresource( { vk::ImageAspectFlagBits::eColor, 0U, 0U, 1U } )
                    .setImageExtent( { target.extent.width, target.extent.height, 1U } )
            );
            record_host_read_barrier(
                commands,
                vk::PipelineStageFlagBits::eTransfer,
                vk::AccessFlagBits::eTransferWrite
            );
            return utils::success( );
        }
    };
};

/// \brief Draws nothing, so only the clear color ends up in the image.
struct DrawNothing
{
    auto operator( )( vk::CommandBuffer const& ) const -> utils::Result< void >
    {
        return utils::success( );
    }
};

} // namespace ltb::vlk
