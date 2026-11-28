// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/objs/vulkan_gpu.hpp"

// project
#include "ltb/vlk/headless_gpu_fixture.hpp"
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
    auto is_initialized( ) const -> bool override
    {
        return true;
    }

    [[nodiscard( "Const getter" )]]
    auto framebuffer_size( ) const -> glm::ivec2 override
    {
        return headless_size;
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

    bool fail_surface_creation = false;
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
    auto       gpu    = objs::VulkanGpu{ window };

    auto const result = gpu.initialize( { } );
    ASSERT_TRUE( result.has_value( ) ) << result.error( ).error_message( );

    EXPECT_TRUE( gpu.is_initialized( ) );
    ASSERT_TRUE( gpu.has_surface( ) );
    EXPECT_TRUE( gpu.surface( ).is_initialized( ) );
    EXPECT_EQ( gpu.surface( ).framebuffer_size( ), ( vk::Extent2D{ 640U, 480U } ) );
}

TEST_F( WindowSurfaceTest, WindowSurfaceErrorIsReported )
{
    auto window                  = HeadlessSurfaceWindow{ };
    window.fail_surface_creation = true;

    auto       gpu    = objs::VulkanGpu{ window };
    auto const result = gpu.initialize( { } );

    ASSERT_FALSE( result.has_value( ) );
    EXPECT_NE(
        result.error( ).error_message( ).find( "This window has no surface" ),
        std::string::npos
    ) << result.error( ).error_message( );
    EXPECT_FALSE( gpu.is_initialized( ) );
}

// Needs a display as well as a GPU, so it is skipped on machines without one. The
// fixture's windowless GPU is only used to skip the test when there is no Vulkan device.
TEST_F( HeadlessGpuTest, GpuPresentsToAGlfwWindowItDoesNotOwn )
{
    auto glfw = window::GlfwContext{ };
    if ( !glfw.initialize( ) || ( GLFW_FALSE == ::glfwVulkanSupported( ) ) )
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

    auto const window = window::ExternalGlfwWindow{ handle.get( ) };
    ASSERT_TRUE( window.is_initialized( ) );
    EXPECT_EQ( window.get( ), handle.get( ) );

    auto       gpu    = objs::VulkanGpu{ window };
    auto const result = gpu.initialize( { } );
    ASSERT_TRUE( result.has_value( ) ) << result.error( ).error_message( );

    ASSERT_TRUE( gpu.has_surface( ) );
    EXPECT_TRUE( gpu.surface( ).is_initialized( ) );

    auto const size = window.framebuffer_size( );
    EXPECT_GT( size.x, 0 );
    EXPECT_GT( size.y, 0 );
    EXPECT_EQ(
        gpu.surface( ).framebuffer_size( ),
        ( vk::Extent2D{ static_cast< uint32_t >( size.x ), static_cast< uint32_t >( size.y ) } )
    );
}

} // namespace
} // namespace ltb::vlk
