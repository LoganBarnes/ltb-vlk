// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/objs/vulkan_gpu.hpp"

// project
#include "ltb/window/external_glfw_window.hpp"
#include "ltb/window/window.hpp"

// external
#include <gtest/gtest.h>

// These tests fail before a Vulkan instance is created, so they don't need a GPU.
namespace ltb::vlk::objs
{
namespace
{

/// \brief A window that can't tell Vulkan which extensions it needs.
class UnusableWindow : public window::Window
{
public:
    [[nodiscard( "Const getter" )]]
    auto framebuffer_size( ) const -> glm::ivec2 override
    {
        return { 0, 0 };
    }

    [[nodiscard( "Const getter" )]]
    auto vulkan_instance_extensions( ) const -> utils::Result< std::vector< char const* > > override
    {
        ++extension_requests;
        return LTB_MAKE_UNEXPECTED_ERROR( "This window has no extensions" );
    }

    [[nodiscard( "The caller owns the surface" )]]
    auto create_vulkan_surface( vk::Instance const& ) const
        -> utils::Result< vk::SurfaceKHR > override
    {
        ++surface_requests;
        return LTB_MAKE_UNEXPECTED_ERROR( "This window has no surface" );
    }

    mutable int extension_requests = 0;
    mutable int surface_requests   = 0;
};

TEST( VulkanGpuWindowTest, WindowExtensionErrorIsReported )
{
    auto const window = UnusableWindow{ };

    auto const gpu = VulkanGpu::create( window );
    ASSERT_FALSE( gpu.has_value( ) );
    EXPECT_NE(
        gpu.error( ).error_message( ).find( "This window has no extensions" ),
        std::string::npos
    ) << gpu.error( ).error_message( );

    EXPECT_EQ( window.extension_requests, 1 );
    EXPECT_EQ( window.surface_requests, 0 );
}

TEST( VulkanGpuWindowTest, ExternalGlfwWindowCannotBeCreatedFromANullHandle )
{
    auto const window = window::ExternalGlfwWindow::create( nullptr );
    ASSERT_FALSE( window.has_value( ) );

    // The error says what to do about it.
    EXPECT_NE( window.error( ).error_message( ).find( "glfwCreateWindow" ), std::string::npos )
        << window.error( ).error_message( );
}

} // namespace
} // namespace ltb::vlk::objs
