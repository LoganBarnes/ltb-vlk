// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/descriptor_sets.hpp"

// project
#include "ltb/vlk/descriptor_pool.hpp"
#include "ltb/vlk/descriptor_set_layout.hpp"
#include "ltb/vlk/headless_gpu_fixture.hpp"

namespace ltb::vlk
{
namespace
{

class DescriptorSetsTest : public HeadlessGpuTest
{
protected:
    /// \brief A pool that only has room for one set at a time.
    auto create_pool( vk::DescriptorPoolCreateFlags const flags ) -> utils::Result< DescriptorPool >
    {
        return DescriptorPool::create(
            gpu( ).device( ),
            {
                .pool_sizes = { { vk::DescriptorType::eUniformBuffer, 1U } },
                .max_sets   = 1U,
                .flags      = flags,
            }
        );
    }

    auto create_layout( ) -> utils::Result< DescriptorSetLayout >
    {
        return DescriptorSetLayout::create(
            gpu( ).device( ),
            {
                .bindings = { vk::DescriptorSetLayoutBinding{ }
                                  .setBinding( 0U )
                                  .setDescriptorType( vk::DescriptorType::eUniformBuffer )
                                  .setDescriptorCount( 1U )
                                  .setStageFlags( vk::ShaderStageFlagBits::eVertex ) },
            }
        );
    }
};

TEST_F( DescriptorSetsTest, DestroyedSetsAreReturnedToAPoolThatAllowsIt )
{
    auto const pool = create_pool( vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet );
    ASSERT_TRUE( pool.has_value( ) ) << pool.error( ).error_message( );
    auto const layout = create_layout( );
    ASSERT_TRUE( layout.has_value( ) ) << layout.error( ).error_message( );

    // Without returning the sets, the second allocation runs the pool out of memory.
    for ( auto i = 0; i < 3; ++i )
    {
        auto const sets
            = DescriptorSets::create( gpu( ).device( ), *pool, { .layouts = { layout->get( ) } } );
        ASSERT_TRUE( sets.has_value( ) )
            << "iteration " << i << ": " << sets.error( ).error_message( );
    }
}

TEST_F( DescriptorSetsTest, ReplacingSetsReturnsTheOldOnesFirst )
{
    auto const pool = create_pool( vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet );
    ASSERT_TRUE( pool.has_value( ) ) << pool.error( ).error_message( );
    auto const layout = create_layout( );
    ASSERT_TRUE( layout.has_value( ) ) << layout.error( ).error_message( );

    auto const settings = DescriptorSetsSettings{ .layouts = { layout->get( ) } };

    auto sets = DescriptorSets::create( gpu( ).device( ), *pool, settings );
    ASSERT_TRUE( sets.has_value( ) ) << sets.error( ).error_message( );

    // The pool is full, so a second allocation fails while the first still exists.
    EXPECT_FALSE( DescriptorSets::create( gpu( ).device( ), *pool, settings ).has_value( ) );

    // Moving doesn't return or duplicate the sets.
    auto moved = DescriptorSets{ std::move( sets.value( ) ) };
    EXPECT_EQ( moved.get( ).size( ), 1U );
    EXPECT_FALSE( DescriptorSets::create( gpu( ).device( ), *pool, settings ).has_value( ) );
}

TEST_F( DescriptorSetsTest, SetsStayInAPoolThatDoesNotAllowFreeingThem )
{
    auto const pool = create_pool( { } );
    ASSERT_TRUE( pool.has_value( ) ) << pool.error( ).error_message( );
    auto const layout = create_layout( );
    ASSERT_TRUE( layout.has_value( ) ) << layout.error( ).error_message( );

    auto const settings = DescriptorSetsSettings{ .layouts = { layout->get( ) } };
    {
        auto const sets = DescriptorSets::create( gpu( ).device( ), *pool, settings );
        ASSERT_TRUE( sets.has_value( ) ) << sets.error( ).error_message( );
    }

    // The destroyed sets still occupy the pool.
    EXPECT_FALSE( DescriptorSets::create( gpu( ).device( ), *pool, settings ).has_value( ) );
}

} // namespace
} // namespace ltb::vlk
