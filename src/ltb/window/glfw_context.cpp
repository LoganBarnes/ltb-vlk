// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/window/glfw_context.hpp"

// external
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <spdlog/spdlog.h>

namespace ltb::window
{
namespace
{
auto default_glfw_error_callback( int32_t const error, char const* const description ) -> void
{
    spdlog::error( "GLFW Error ({}): {}", error, description );
}

} // namespace

GlfwContext::GlfwContext( GlfwHandle glfw )
    : glfw_( std::move( glfw ) )
{
}

auto GlfwContext::create( ) -> utils::Result< GlfwContext >
{
    // Set the error callback before any GLFW calls to log when things go wrong.
    // The previous callback is ignored because it doesn't need to be restored.
    utils::ignore( ::glfwSetErrorCallback( default_glfw_error_callback ) );

    // Initialize the window framework library.
    auto glfw = std::make_unique< ScopedGlfw >( );
    if ( GLFW_FALSE == glfw->init_value )
    {
        return LTB_MAKE_UNEXPECTED_ERROR( "::glfwInit() failed" );
    }
    spdlog::debug( "::glfwInit()" );

    return GlfwContext{ std::move( glfw ) };
}

auto GlfwContext::poll_events( ) const -> void
{
    ::glfwPollEvents( );
}

auto GlfwContext::wait_for_events( ) const -> void
{
    ::glfwWaitEvents( );
}

} // namespace ltb::window
