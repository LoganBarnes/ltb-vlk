// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/device_memory.hpp"

// project
#include "ltb/vlk/headless_gpu_fixture.hpp"

// standard
#include <vector>

namespace ltb::vlk
{
namespace
{

class DeviceMemoryTest : public HeadlessGpuTest
{
protected:
    auto host_visible_memory( ) -> utils::Result< DeviceMemory >
    {
        LTB_CHECK(
            auto const memory_type_index,
            gpu( ).physical_device( ).find_memory_type_index(
                { vk::MemoryRequirements{ 256U, 0U, ~0U } },
                vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent
            )
        );
        return DeviceMemory::create(
            gpu( ).device( ),
            { .allocation_size = 256U, .memory_type_index = memory_type_index }
        );
    }
};

TEST_F( DeviceMemoryTest, UnmapIsSafeToCallRepeatedly )
{
    auto memory = host_visible_memory( );
    ASSERT_TRUE( memory.has_value( ) ) << memory.error( ).error_message( );

    memory->unmap( ); // Not mapped yet

    ASSERT_TRUE( memory->map( ).has_value( ) );
    memory->unmap( );
    memory->unmap( ); // Already unmapped

    // Can be mapped again after unmapping.
    EXPECT_TRUE( memory->map( ).has_value( ) );
}

TEST_F( DeviceMemoryTest, MoveTransfersOwnershipAndMappedState )
{
    auto memory = host_visible_memory( );
    ASSERT_TRUE( memory.has_value( ) ) << memory.error( ).error_message( );
    ASSERT_TRUE( memory->map( ).has_value( ) );

    auto moved = DeviceMemory{ std::move( memory.value( ) ) };
    EXPECT_TRUE( moved.get( ) );
    EXPECT_EQ( moved.size( ), 256U );

    // Still mapped, so mapping again is an error until it's unmapped.
    EXPECT_FALSE( moved.map( ).has_value( ) );
    moved.unmap( );
    EXPECT_TRUE( moved.map( ).has_value( ) );
}

TEST_F( DeviceMemoryTest, MoveAssignmentReplacesTheMemoryAndMappedState )
{
    auto first = host_visible_memory( );
    ASSERT_TRUE( first.has_value( ) ) << first.error( ).error_message( );
    auto second = host_visible_memory( );
    ASSERT_TRUE( second.has_value( ) ) << second.error( ).error_message( );

    ASSERT_TRUE( first->map( ).has_value( ) );
    auto const second_handle = second->get( );

    // The mapped memory being replaced is unmapped and freed.
    first.value( ) = std::move( second.value( ) );
    EXPECT_EQ( first->get( ), second_handle );

    // The memory that was moved in wasn't mapped.
    EXPECT_TRUE( first->map( ).has_value( ) );
}

TEST_F( DeviceMemoryTest, CanBeStoredInAVector )
{
    auto memories = std::vector< DeviceMemory >{ };
    for ( auto i = 0; i < 2; ++i )
    {
        auto memory = host_visible_memory( );
        ASSERT_TRUE( memory.has_value( ) ) << memory.error( ).error_message( );
        memories.push_back( std::move( memory.value( ) ) );
    }

    EXPECT_TRUE( memories[ 0 ].get( ) );
    EXPECT_TRUE( memories[ 1 ].get( ) );
}

} // namespace
} // namespace ltb::vlk
