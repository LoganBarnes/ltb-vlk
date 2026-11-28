// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/objs/vulkan_gpu.hpp"

// project
#include "ltb/vlk/headless_gpu_fixture.hpp"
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

constexpr auto headless_size = glm::ivec2{ 640, 480 };

/// \brief A window from "another framework": it has no operating system window and
///        presents to a VK_EXT_headless_surface, so it works without a display.
class HeadlessSurfaceWindow : public window::Window
{
public:
    [[nodiscard( "Const getter" )]]
    auto framebuffer_size( ) const -> glm::ivec2 override
    {
        return size;
    }

    [[nodiscard( "Const getter" )]]
    auto vulkan_instance_extensions( ) const -> utils::Result< std::vector< char const* > > override
    {
        return std::vector< char const* >{
            VK_KHR_SURFACE_EXTENSION_NAME,
            VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME,
        };
    }

    [[nodiscard( "The caller owns the surface" )]]
    auto create_vulkan_surface( vk::Instance const& instance ) const
        -> utils::Result< vk::SurfaceKHR > override
    {
        if ( fail_surface_creation )
        {
            return LTB_MAKE_UNEXPECTED_ERROR( "This window has no surface" );
        }
        auto const created
            = instance.createHeadlessSurfaceEXT( vk::HeadlessSurfaceCreateInfoEXT{ } );
        if ( vk::Result::eSuccess != created.result )
        {
            return LTB_MAKE_UNEXPECTED_ERROR(
                "createHeadlessSurfaceEXT() failed: {}",
                vk::to_string( created.result )
            );
        }
        return created.value;
    }

    glm::ivec2 size                  = headless_size;
    bool       fail_surface_creation = false;
};

auto headless_surfaces_are_supported( ) -> bool
{
    auto const extensions = vk::enumerateInstanceExtensionProperties( );
    if ( vk::Result::eSuccess != extensions.result )
    {
        return false;
    }
    return std::ranges::any_of( extensions.value, []( vk::ExtensionProperties const& extension ) {
        return std::string_view{ extension.extensionName }
            == VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME;
    } );
}

// Uses the fixture's windowless GPU only to skip these tests when there is no Vulkan device.
class WindowSurfaceTest : public HeadlessGpuTest
{
protected:
    void SetUp( ) override
    {
        HeadlessGpuTest::SetUp( );
        if ( IsSkipped( ) || HasFatalFailure( ) )
        {
            return;
        }
        if ( !headless_surfaces_are_supported( ) )
        {
            GTEST_SKIP( ) << VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME << " isn't supported";
        }
    }
};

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
