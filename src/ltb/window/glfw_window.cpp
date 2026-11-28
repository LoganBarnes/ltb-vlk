// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/window/glfw_window.hpp"

// project
#include "ltb/window/glfw_context.hpp"

// external
#include <spdlog/spdlog.h>

namespace ltb::window
{

GlfwWindow::GlfwWindow( GlfwWindowHandle window, std::unique_ptr< CallbackData > callback_data )
    : window_( std::move( window ) )
    , callback_data_( std::move( callback_data ) )
{
}

auto GlfwWindow::create( GlfwContext const& context, WindowSettings const& settings )
    -> utils::Result< GlfwWindow >
{
    // The context isn't used directly: having one proves GLFW is initialized.
    utils::ignore( context );

    LTB_CHECK( apply_window_hints( settings ) );
    LTB_CHECK( auto const initial_size, get_initial_window_size( settings ) );

    // Create the window.
    auto window = GlfwWindowHandle{
        ::glfwCreateWindow(
            initial_size.x,
            initial_size.y,
            settings.title.data( ),
            nullptr,
            nullptr
        ),
    };
    if ( nullptr == window )
    {
        return LTB_MAKE_UNEXPECTED_ERROR( "::glfwCreateWindow() failed" );
    }
    spdlog::debug( "::glfwCreateWindow()" );

    LTB_CHECK( auto callback_data, set_callbacks( window.get( ) ) );

    return GlfwWindow{ std::move( window ), std::move( callback_data ) };
}

auto GlfwWindow::should_close( ) const -> bool
{
    return ::glfwWindowShouldClose( window_.get( ) );
}

auto GlfwWindow::resized( ) const -> std::optional< glm::ivec2 >
{
    return callback_data_->resized_framebuffer;
}

auto GlfwWindow::reset_callback_data( ) const -> void
{
    callback_data_->resized_framebuffer = std::nullopt;
}

auto GlfwWindow::framebuffer_size( ) const -> glm::ivec2
{
    auto size = glm::ivec2{ 0, 0 };
    ::glfwGetFramebufferSize( window_.get( ), &size.x, &size.y );
    return size;
}

auto GlfwWindow::vulkan_instance_extensions( ) const -> utils::Result< std::vector< char const* > >
{
    return get_vulkan_instance_extensions( );
}

auto GlfwWindow::create_vulkan_surface( vk::Instance const& instance ) const
    -> utils::Result< vk::SurfaceKHR >
{
    return window::create_vulkan_surface( window_.get( ), instance );
}

auto GlfwWindow::get( ) const -> GLFWwindow*
{
    return window_.get( );
}

} // namespace ltb::window
