// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/command_pool.hpp"
#include "ltb/vlk/render_pass.hpp"

// project
#include "ltb/vlk/headless_gpu_fixture.hpp"

namespace ltb::vlk
{
namespace
{

using CommandPoolTest = HeadlessGpuTest;
using RenderPassTest  = HeadlessGpuTest;

TEST_F( CommandPoolTest, DefaultSettingsUseTheGraphicsQueue )
{
    auto const pool = CommandPool::create( gpu( ).device( ) );
    ASSERT_TRUE( pool.has_value( ) ) << pool.error( ).error_message( );
    EXPECT_TRUE( pool->get( ) );
}

TEST_F( RenderPassTest, StoredSettingsPointAtTheirOwnAttachmentReferences )
{
    auto settings_3d
        = render_pass_settings_3d( vk::Format::eB8G8R8A8Unorm, vk::Format::eD32Sfloat );

    // The fixture's GPU has no window, so the color attachment can't end up presentable.
    settings_3d.attachments.front( ).setFinalLayout( vk::ImageLayout::eTransferSrcOptimal );

    auto render_pass = RenderPass::create( gpu( ).device( ), std::move( settings_3d ) );
    ASSERT_TRUE( render_pass.has_value( ) ) << render_pass.error( ).error_message( );

    // Still true after the render pass (and so its settings) has been moved.
    auto const  moved    = RenderPass{ std::move( render_pass.value( ) ) };
    auto const& settings = moved.settings( );

    ASSERT_EQ( settings.subpasses.size( ), 1U );
    EXPECT_EQ( settings.subpasses[ 0 ].pDepthStencilAttachment, &settings.depth_attachment_ref );
    EXPECT_EQ( settings.subpasses[ 0 ].pColorAttachments, settings.color_attachment_refs.data( ) );
}

TEST_F( RenderPassTest, FailsIfAnAttachmentFormatIsUndefinedAndThereIsNoSwapchain )
{
    EXPECT_FALSE( RenderPass::create( gpu( ).device( ), RenderPassSettings{ } ).has_value( ) );
}

} // namespace
} // namespace ltb::vlk
