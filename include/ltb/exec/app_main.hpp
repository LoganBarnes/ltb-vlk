// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/window/glfw_context.hpp"
#include "ltb/window/glfw_update_loop.hpp"
#include "ltb/window/glfw_window.hpp"

// external
#include <spdlog/spdlog.h>

namespace ltb::exec
{
namespace detail
{

template < typename WindowedApp >
auto windowed_app_main_impl( window::WindowSettings const& window_settings )
    -> utils::Result< void >
{
#if !defined( NDEBUG )
    spdlog::set_level( spdlog::level::debug );
#endif

    LTB_CHECK( auto const glfw, window::GlfwContext::create( ) );
    LTB_CHECK( auto const window, window::GlfwWindow::create( glfw, window_settings ) );

    // The window stays where it is from here on: the app's GPU objects point to it.
    LTB_CHECK( auto app, WindowedApp::create( window ) );

    return window::run_update_loop( glfw, window, app );
}

} // namespace detail

template < typename WindowedApp >
auto windowed_app_main( window::WindowSettings window_settings ) -> int32
{
    if ( auto result = detail::windowed_app_main_impl< WindowedApp >( window_settings ) )
    {
        spdlog::info( "Exiting without errors" );
        return EXIT_SUCCESS;
    }
    else
    {
        spdlog::error( result.error( ).debug_error_message( ) );
        return EXIT_FAILURE;
    }
}

template < typename WindowedApp >
auto windowed_app_main( int32 const argc, char const* const* const argv ) -> int32
{
    auto title = std::string{ "Windowed Application" };
    if ( argc > 0 )
    {
        auto const executable_path = std::filesystem::path{ argv[ 0 ] };

        title = executable_path.filename( ).string( );
    }

    /// \todo: Convert command line args to settings

    return windowed_app_main< WindowedApp >( window::WindowSettings{ .title = title } );
}

} // namespace ltb::exec
