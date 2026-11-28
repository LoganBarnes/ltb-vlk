// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/objs/vulkan_gpu.hpp"

// project
#include "ltb/vlk/headless_gpu_fixture.hpp"
#include "ltb/vlk/headless_surface_window.hpp"
#include "ltb/vlk/objs/vulkan_presentation.hpp"
#include "ltb/window/external_glfw_window.hpp"
#include "ltb/window/glfw_context.hpp"
#include "ltb/window/glfw_utils.hpp"
#include "ltb/window/window.hpp"

// standard
#include <algorithm>

namespace ltb::vlk
{
namespace
{

TEST_F( WindowSurfaceTest, GpuPresentsToAnyWindowImplementation )
{
    auto const window = HeadlessSurfaceWindow{ };

    auto const gpu = objs::VulkanGpu::create( window );
    ASSERT_TRUE( gpu.has_value( ) ) << gpu.error( ).error_message( );

    ASSERT_TRUE( gpu->has_surface( ) );
    EXPECT_TRUE( gpu->surface( ).get( ) );
    EXPECT_EQ( gpu->surface( ).framebuffer_size( ), ( vk::Extent2D{ 640U, 480U } ) );
}

TEST_F( WindowSurfaceTest, SurfaceStillReadsTheWindowAfterTheGpuIsMoved )
{
    auto const window = HeadlessSurfaceWindow{ };

    auto gpu = objs::VulkanGpu::create( window );
    ASSERT_TRUE( gpu.has_value( ) ) << gpu.error( ).error_message( );

    auto const moved = objs::VulkanGpu{ std::move( gpu.value( ) ) };
    EXPECT_EQ( moved.surface( ).framebuffer_size( ), ( vk::Extent2D{ 640U, 480U } ) );
}

TEST_F( WindowSurfaceTest, WindowSurfaceErrorIsReported )
{
    auto window                  = HeadlessSurfaceWindow{ };
    window.fail_surface_creation = true;

    auto const gpu = objs::VulkanGpu::create( window );

    ASSERT_FALSE( gpu.has_value( ) );
    EXPECT_NE(
        gpu.error( ).error_message( ).find( "This window has no surface" ),
        std::string::npos
    ) << gpu.error( ).error_message( );
}

TEST_F( WindowSurfaceTest, PresentationIsRebuiltWhenTheWindowSizeChanges )
{
    auto window = HeadlessSurfaceWindow{ };

    auto const gpu = objs::VulkanGpu::create( window );
    ASSERT_TRUE( gpu.has_value( ) ) << gpu.error( ).error_message( );

    auto presentation = objs::VulkanPresentation::create( *gpu );
    ASSERT_TRUE( presentation.has_value( ) ) << presentation.error( ).error_message( );

    auto const image_count = presentation->swapchain( ).images( ).size( );
    EXPECT_GT( image_count, 0U );
    EXPECT_EQ( presentation->swapchain_image_views( ).size( ), image_count );
    EXPECT_EQ( presentation->framebuffers( ).size( ), image_count );
    EXPECT_EQ( presentation->swapchain( ).settings( ).extent, ( vk::Extent2D{ 640U, 480U } ) );

    // Same size: nothing is rebuilt.
    auto const original_swapchain = presentation->swapchain( ).get( );
    ASSERT_TRUE( presentation->rebuild( *gpu, { } ).has_value( ) );
    EXPECT_EQ( presentation->swapchain( ).get( ), original_swapchain );

    // A minimized window keeps the current swapchain.
    window.size = { 0, 0 };
    ASSERT_TRUE( presentation->rebuild( *gpu, { .rebuild = objs::Rebuild::Always } ).has_value( ) );
    EXPECT_EQ( presentation->swapchain( ).get( ), original_swapchain );

    // A new size replaces the swapchain and everything built on it.
    window.size        = { 320, 240 };
    auto const resized = presentation->rebuild( *gpu, { } );
    ASSERT_TRUE( resized.has_value( ) ) << resized.error( ).error_message( );

    EXPECT_NE( presentation->swapchain( ).get( ), original_swapchain );
    EXPECT_EQ( presentation->swapchain( ).settings( ).extent, ( vk::Extent2D{ 320U, 240U } ) );
    EXPECT_EQ(
        presentation->framebuffers( ).size( ),
        presentation->swapchain( ).images( ).size( )
    );

    // The same size again, but forced.
    auto const resized_swapchain = presentation->swapchain( ).get( );
    auto const forced = presentation->rebuild( *gpu, { .rebuild = objs::Rebuild::Always } );
    ASSERT_TRUE( forced.has_value( ) ) << forced.error( ).error_message( );
    EXPECT_NE( presentation->swapchain( ).get( ), resized_swapchain );
}

TEST_F( WindowSurfaceTest, RebuildingKeepsTheSwapchainSettings )
{
    auto const window = HeadlessSurfaceWindow{ };

    auto const gpu = objs::VulkanGpu::create( window );
    ASSERT_TRUE( gpu.has_value( ) ) << gpu.error( ).error_message( );

    // FIFO is the one present mode every device supports.
    auto const fifo_only    = std::vector{ vk::PresentModeKHR::eFifo };
    auto       presentation = objs::VulkanPresentation::
        create( *gpu, { .swapchain = { .preferred_present_modes = fifo_only } } );
    ASSERT_TRUE( presentation.has_value( ) ) << presentation.error( ).error_message( );

    auto const rebuilt = presentation->rebuild( *gpu, { .rebuild = objs::Rebuild::Always } );
    ASSERT_TRUE( rebuilt.has_value( ) ) << rebuilt.error( ).error_message( );
    EXPECT_EQ( presentation->swapchain( ).settings( ).preferred_present_modes, fifo_only );

    // Settings given to the rebuild replace them.
    auto const defaults = SwapchainSettings{ };
    auto const replaced
        = presentation
              ->rebuild( *gpu, { .rebuild = objs::Rebuild::Always, .swapchain = defaults } );
    ASSERT_TRUE( replaced.has_value( ) ) << replaced.error( ).error_message( );
    EXPECT_EQ(
        presentation->swapchain( ).settings( ).preferred_present_modes,
        defaults.preferred_present_modes
    );
}

// Needs a display as well as a GPU, so it is skipped on machines without one. The
// fixture's windowless GPU is only used to skip the test when there is no Vulkan device.
TEST_F( HeadlessGpuTest, GpuPresentsToAGlfwWindowItDoesNotOwn )
{
    auto const glfw = window::GlfwContext::create( );
    if ( !glfw || ( GLFW_FALSE == ::glfwVulkanSupported( ) ) )
    {
        GTEST_SKIP( ) << "GLFW can't create Vulkan windows here";
    }

    ::glfwWindowHint( GLFW_CLIENT_API, GLFW_NO_API );
    ::glfwWindowHint( GLFW_VISIBLE, GLFW_FALSE );
    auto const handle = window::GlfwWindowHandle{
        ::glfwCreateWindow( headless_size.x, headless_size.y, "ltb-vlk test", nullptr, nullptr ),
    };
    if ( nullptr == handle )
    {
        GTEST_SKIP( ) << "GLFW can't create a window here";
    }

    auto const window = window::ExternalGlfwWindow::create( handle.get( ) );
    ASSERT_TRUE( window.has_value( ) ) << window.error( ).error_message( );
    EXPECT_EQ( window->get( ), handle.get( ) );

    auto const gpu = objs::VulkanGpu::create( window.value( ) );
    ASSERT_TRUE( gpu.has_value( ) ) << gpu.error( ).error_message( );

    ASSERT_TRUE( gpu->has_surface( ) );
    EXPECT_TRUE( gpu->surface( ).get( ) );

    auto const size = window->framebuffer_size( );
    EXPECT_GT( size.x, 0 );
    EXPECT_GT( size.y, 0 );
    EXPECT_EQ(
        gpu->surface( ).framebuffer_size( ),
        ( vk::Extent2D{ static_cast< uint32_t >( size.x ), static_cast< uint32_t >( size.y ) } )
    );
}

} // namespace
} // namespace ltb::vlk
