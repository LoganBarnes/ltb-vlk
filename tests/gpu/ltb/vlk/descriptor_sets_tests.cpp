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
    /// \brief A pool that only has room for `max_sets` sets at a time.
    auto create_pool( vk::DescriptorPoolCreateFlags const flags, uint32_t const max_sets = 1U )
        -> utils::Result< DescriptorPool >
    {
        return DescriptorPool::create(
            gpu( ).device( ),
            {
                .pool_sizes = { { vk::DescriptorType::eUniformBuffer, max_sets } },
                .max_sets   = max_sets,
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

// A driver doesn't have to refuse an allocation from a full pool (Mesa's lavapipe doesn't),
// so these tests never expect one to fail. Where a driver does refuse, the first test
// fails unless destroyed sets are returned. Everywhere, the validation layer (whose errors
// fail the test) reports sets that are returned to a pool that doesn't allow it.

TEST_F( DescriptorSetsTest, DestroyedSetsAreReturnedToAPoolThatAllowsIt )
{
    auto const pool = create_pool( vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet );
    ASSERT_TRUE( pool.has_value( ) ) << pool.error( ).error_message( );
    auto const layout = create_layout( );
    ASSERT_TRUE( layout.has_value( ) ) << layout.error( ).error_message( );

    for ( auto i = 0; i < 3; ++i )
    {
        auto const sets
            = DescriptorSets::create( gpu( ).device( ), *pool, { .layouts = { layout->get( ) } } );
        ASSERT_TRUE( sets.has_value( ) )
            << "iteration " << i << ": " << sets.error( ).error_message( );
    }
}

TEST_F( DescriptorSetsTest, MovingKeepsTheSetsAndAssigningReturnsTheOldOnes )
{
    constexpr auto max_sets = 2U;
    auto const pool = create_pool( vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet, max_sets );
    ASSERT_TRUE( pool.has_value( ) ) << pool.error( ).error_message( );
    auto const layout = create_layout( );
    ASSERT_TRUE( layout.has_value( ) ) << layout.error( ).error_message( );

    auto const settings = DescriptorSetsSettings{ .layouts = { layout->get( ) } };

    auto first = DescriptorSets::create( gpu( ).device( ), *pool, settings );
    ASSERT_TRUE( first.has_value( ) ) << first.error( ).error_message( );
    auto const first_set = first->get( ).front( );

    // Moving hands over the same set. The moved-from object returns nothing when it is
    // destroyed (returning a set twice is a validation error).
    auto kept = DescriptorSets{ std::move( first.value( ) ) };
    ASSERT_EQ( kept.get( ).size( ), 1U );
    EXPECT_EQ( kept.get( ).front( ), first_set );

    // The pool is now full.
    auto second = DescriptorSets::create( gpu( ).device( ), *pool, settings );
    ASSERT_TRUE( second.has_value( ) ) << second.error( ).error_message( );
    auto const second_set = second->get( ).front( );

    // Assigning returns the set being replaced, which makes room for a third.
    kept = std::move( second.value( ) );
    EXPECT_EQ( kept.get( ).front( ), second_set );

    auto const third = DescriptorSets::create( gpu( ).device( ), *pool, settings );
    EXPECT_TRUE( third.has_value( ) ) << third.error( ).error_message( );
}

TEST_F( DescriptorSetsTest, SetsAreNotReturnedToAPoolThatDoesNotAllowIt )
{
    auto const pool = create_pool( { } );
    ASSERT_TRUE( pool.has_value( ) ) << pool.error( ).error_message( );
    auto const layout = create_layout( );
    ASSERT_TRUE( layout.has_value( ) ) << layout.error( ).error_message( );

    // Returning these sets would be a validation error, which fails the test.
    auto const sets
        = DescriptorSets::create( gpu( ).device( ), *pool, { .layouts = { layout->get( ) } } );
    ASSERT_TRUE( sets.has_value( ) ) << sets.error( ).error_message( );
    EXPECT_EQ( sets->get( ).size( ), 1U );
}

} // namespace
} // namespace ltb::vlk
