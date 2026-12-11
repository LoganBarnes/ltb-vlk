// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/rt/ray_tracing_functions.hpp"

// project
#include "ltb/vlk/headless_gpu_fixture.hpp"

namespace ltb::vlk
{
namespace
{

// A device created with the default settings, which don't enable ray tracing.
using RayTracingFunctionsTest = HeadlessGpuTest;

TEST_F( RayTracingFunctionsTest, NeedsADeviceCreatedForRayTracing )
{
    auto const functions = RayTracingFunctions::create( gpu( ).device( ) );

    ASSERT_FALSE( functions.has_value( ) );
    EXPECT_NE( functions.error( ).error_message( ).find( "enable_ray_tracing" ), std::string::npos )
        << functions.error( ).error_message( );
}

} // namespace
} // namespace ltb::vlk
