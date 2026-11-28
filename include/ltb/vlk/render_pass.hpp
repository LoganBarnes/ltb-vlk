// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/utils/result.hpp"
#include "ltb/vlk/fwd.hpp"
#include "ltb/vlk/vulkan.hpp"

// standard
#include <memory>
#include <vector>

namespace ltb::vlk
{

/// \brief Everything needed to create a render pass.
///
/// `subpasses` point into this struct's own `color_attachment_refs` and
/// `depth_attachment_ref`, so after a copy or move those pointers still refer to the
/// original object. RenderPass::create() re-points them, so pass settings to it by
/// value and don't use the subpass pointers of a copy directly.
struct RenderPassSettings
{
    vk::Format color_attachment_format = vk::Format::eUndefined;
    vk::Format depth_attachment_format = vk::Format::eD32Sfloat;

    std::vector< vk::AttachmentDescription > attachments = {
        vk::AttachmentDescription{ }
            .setFormat( color_attachment_format )
            .setSamples( vk::SampleCountFlagBits::e1 )
            .setLoadOp( vk::AttachmentLoadOp::eClear )
            .setStoreOp( vk::AttachmentStoreOp::eStore )
            .setStencilLoadOp( vk::AttachmentLoadOp::eDontCare )
            .setStencilStoreOp( vk::AttachmentStoreOp::eDontCare )
            .setInitialLayout( vk::ImageLayout::eUndefined )
            .setFinalLayout( vk::ImageLayout::ePresentSrcKHR ),
        vk::AttachmentDescription{ }
            .setFormat( depth_attachment_format )
            .setSamples( vk::SampleCountFlagBits::e1 )
            .setLoadOp( vk::AttachmentLoadOp::eClear )
            .setStoreOp( vk::AttachmentStoreOp::eDontCare )
            .setStencilLoadOp( vk::AttachmentLoadOp::eDontCare )
            .setStencilStoreOp( vk::AttachmentStoreOp::eDontCare )
            .setInitialLayout( vk::ImageLayout::eUndefined )
            .setFinalLayout( vk::ImageLayout::eDepthStencilAttachmentOptimal ),
    };

    std::vector< vk::AttachmentReference > color_attachment_refs = {
        vk::AttachmentReference{ }.setAttachment( 0 ).setLayout(
            vk::ImageLayout::eColorAttachmentOptimal
        ),
    };

    vk::AttachmentReference depth_attachment_ref
        = vk::AttachmentReference{ }.setAttachment( 1 ).setLayout(
            vk::ImageLayout::eDepthStencilAttachmentOptimal
        );

    std::vector< vk::SubpassDescription > subpasses = {
        vk::SubpassDescription{ }
            .setPipelineBindPoint( vk::PipelineBindPoint::eGraphics )
            .setColorAttachments( color_attachment_refs )
            .setPDepthStencilAttachment( &depth_attachment_ref ),
    };

    std::vector< vk::SubpassDependency > dependencies = {
        vk::SubpassDependency{ }
            .setSrcSubpass( VK_SUBPASS_EXTERNAL )
            .setDstSubpass( 0U )
            .setSrcStageMask(
                vk::PipelineStageFlagBits::eColorAttachmentOutput
                | vk::PipelineStageFlagBits::eLateFragmentTests
            )
            .setSrcAccessMask( vk::AccessFlagBits::eDepthStencilAttachmentWrite )
            .setDstStageMask(
                vk::PipelineStageFlagBits::eColorAttachmentOutput
                | vk::PipelineStageFlagBits::eEarlyFragmentTests
            )
            .setDstAccessMask(
                vk::AccessFlagBits::eColorAttachmentWrite
                | vk::AccessFlagBits::eDepthStencilAttachmentWrite
            ),
    };
};

auto render_pass_settings_3d( vk::Format color_format, vk::Format depth_format )
    -> RenderPassSettings;

auto render_pass_settings_2d( vk::Format color_format ) -> RenderPassSettings;

class RenderPass
{
public:
    /// \brief Creates a render pass. An attachment with an undefined format that is
    ///        presented takes its format from `swapchain`, if one is given.
    static auto create(
        Device const&      device,
        RenderPassSettings settings,
        Swapchain const*   swapchain = nullptr
    ) -> utils::Result< RenderPass >;

    [[nodiscard( "Const getter" )]]
    auto get( ) const -> vk::RenderPass const&;
    auto get( ) -> vk::RenderPass&;

    [[nodiscard( "Const getter" )]]
    auto settings( ) const -> RenderPassSettings const&;

private:
    RenderPass( std::unique_ptr< RenderPassSettings > settings, vk::UniqueRenderPass render_pass );

    // On the heap so the pointers inside the settings stay valid when the render pass moves.
    std::unique_ptr< RenderPassSettings > settings_;
    vk::UniqueRenderPass                  render_pass_;
};

} // namespace ltb::vlk
