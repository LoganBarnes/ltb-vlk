// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/fence.hpp"

// project
#include "ltb/vlk/headless_gpu_fixture.hpp"

namespace ltb::vlk
{
namespace
{

using FenceTest = HeadlessGpuTest;

TEST_F( FenceTest, DefaultFenceStartsSignaled )
{
    auto const fence = Fence::create( gpu( ).device( ) );
    ASSERT_TRUE( fence.has_value( ) ) << fence.error( ).error_message( );

    EXPECT_EQ( gpu( ).device( ).get( ).getFenceStatus( fence->get( ) ), vk::Result::eSuccess );
}

TEST_F( FenceTest, FenceCreatedWithoutFlagsStartsUnsignaled )
{
    auto const fence = Fence::create( gpu( ).device( ), FenceSettings{ .flags = { } } );
    ASSERT_TRUE( fence.has_value( ) ) << fence.error( ).error_message( );

    EXPECT_EQ( gpu( ).device( ).get( ).getFenceStatus( fence->get( ) ), vk::Result::eNotReady );
}

} // namespace
} // namespace ltb::vlk
