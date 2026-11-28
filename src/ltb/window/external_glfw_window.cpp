// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/window/external_glfw_window.hpp"

// project
#include "ltb/window/glfw_utils.hpp"

namespace ltb::window
{

ExternalGlfwWindow::ExternalGlfwWindow( GLFWwindow* const window )
    : window_( window )
{
}

auto ExternalGlfwWindow::create( GLFWwindow* const window ) -> utils::Result< ExternalGlfwWindow >
{
    LTB_CHECK_VALID(
        nullptr != window,
        "the GLFW window is null. Create it with glfwCreateWindow first"
    );
    return ExternalGlfwWindow{ window };
}

auto ExternalGlfwWindow::framebuffer_size( ) const -> glm::ivec2
{
    auto size = glm::ivec2{ 0, 0 };
    ::glfwGetFramebufferSize( window_, &size.x, &size.y );
    return size;
}

auto ExternalGlfwWindow::vulkan_instance_extensions( ) const
    -> utils::Result< std::vector< char const* > >
{
    return get_vulkan_instance_extensions( );
}

auto ExternalGlfwWindow::create_vulkan_surface( vk::Instance const& instance ) const
    -> utils::Result< vk::SurfaceKHR >
{
    return window::create_vulkan_surface( window_, instance );
}

auto ExternalGlfwWindow::get( ) const -> GLFWwindow*
{
    return window_;
}

} // namespace ltb::window
