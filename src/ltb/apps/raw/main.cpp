// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////

// project
#include "app.hpp"
#include "ltb/utils/types.hpp"

// external
#include <spdlog/spdlog.h>

auto main( ltb::int32 const argc, char const* argv[] ) -> int
{
    ltb::utils::ignore( argc, argv );

    auto app = ltb::RawApp::create( );
    if ( !app )
    {
        spdlog::
            error( "Failed to create the application: {}", app.error( ).debug_error_message( ) );
        return EXIT_FAILURE;
    }

    while ( app->running( ) )
    {
        app->render( );
    }
    return EXIT_SUCCESS;
}
