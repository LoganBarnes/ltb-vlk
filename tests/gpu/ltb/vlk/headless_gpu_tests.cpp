// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/headless_gpu_fixture.hpp"

// project
#include "ltb/vlk/fence.hpp"

namespace ltb::vlk
{
namespace
{

TEST_F( HeadlessGpuTest, IsCreatedWithoutASurface )
{
    EXPECT_FALSE( gpu( ).has_surface( ) );
    EXPECT_TRUE( gpu( ).device( ).get( ) );
    EXPECT_TRUE( gpu( ).physical_device( ).get( ) );
}

TEST_F( HeadlessGpuTest, StillWorksAfterBeingMoved )
{
    auto moved = objs::VulkanGpu{ std::move( gpu( ) ) };

    // Nothing in the GPU refers to where it used to be, so it can still create objects.
    EXPECT_TRUE( Fence::create( moved.device( ) ).has_value( ) );

    // Put it back so the fixture tears down a valid GPU.
    gpu( ) = std::move( moved );
    EXPECT_TRUE( Fence::create( gpu( ).device( ) ).has_value( ) );
}

} // namespace
} // namespace ltb::vlk
