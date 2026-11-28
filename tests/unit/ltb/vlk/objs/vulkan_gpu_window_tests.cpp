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

class UnusableWindow : public window::Window
{
public:
    explicit UnusableWindow( bool const initialized )
        : initialized_( initialized )
    {
    }

    [[nodiscard( "Const getter" )]]
    auto is_initialized( ) const -> bool override
    {
        return initialized_;
    }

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

private:
    bool initialized_;
};

TEST( VulkanGpuWindowTest, GpuWithAWindowHasASurfaceBeforeItIsInitialized )
{
    auto const window = UnusableWindow{ true };
    auto const gpu    = VulkanGpu{ window };

    EXPECT_TRUE( gpu.has_surface( ) );
    EXPECT_FALSE( gpu.surface( ).is_initialized( ) );
    EXPECT_FALSE( gpu.is_initialized( ) );
}

TEST( VulkanGpuWindowTest, UninitializedWindowFailsBeforeItIsAskedForAnything )
{
    auto const window = UnusableWindow{ false };
    auto       gpu    = VulkanGpu{ window };

    EXPECT_FALSE( gpu.initialize( { } ).has_value( ) );
    EXPECT_FALSE( gpu.is_initialized( ) );
    EXPECT_EQ( window.extension_requests, 0 );
    EXPECT_EQ( window.surface_requests, 0 );
}

TEST( VulkanGpuWindowTest, WindowExtensionErrorIsReported )
{
    auto const window = UnusableWindow{ true };
    auto       gpu    = VulkanGpu{ window };

    auto const result = gpu.initialize( { } );
    ASSERT_FALSE( result.has_value( ) );
    EXPECT_NE(
        result.error( ).error_message( ).find( "This window has no extensions" ),
        std::string::npos
    ) << result.error( ).error_message( );

    EXPECT_FALSE( gpu.is_initialized( ) );
    EXPECT_EQ( window.extension_requests, 1 );
    EXPECT_EQ( window.surface_requests, 0 );
}

TEST( VulkanGpuWindowTest, NullExternalGlfwWindowIsNotInitialized )
{
    auto const window = window::ExternalGlfwWindow{ nullptr };
    EXPECT_FALSE( window.is_initialized( ) );
    EXPECT_EQ( window.get( ), nullptr );
    EXPECT_EQ( window.framebuffer_size( ), ( glm::ivec2{ 0, 0 } ) );

    auto gpu = VulkanGpu{ window };
    EXPECT_FALSE( gpu.initialize( { } ).has_value( ) );
}

} // namespace
} // namespace ltb::vlk::objs
