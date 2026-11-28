// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/descriptor_sets.hpp"

// project
#include "ltb/utils/container_utils.hpp"
#include "ltb/utils/ignore.hpp"
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/descriptor_pool.hpp"
#include "ltb/vlk/device.hpp"

// standard
#include <utility>

namespace ltb::vlk
{

DescriptorSets::DescriptorSets(
    DescriptorSetsSettings           settings,
    FreeTo const                     free_to,
    std::vector< vk::DescriptorSet > descriptor_sets
)
    : settings_( std::move( settings ) )
    , free_to_( free_to )
    , descriptor_sets_( std::move( descriptor_sets ) )
{
}

DescriptorSets::DescriptorSets( DescriptorSets&& other ) noexcept
    : settings_( std::move( other.settings_ ) )
    , free_to_( std::exchange( other.free_to_, { } ) )
    , descriptor_sets_( std::exchange( other.descriptor_sets_, { } ) )
{
}

auto DescriptorSets::operator=( DescriptorSets&& other ) noexcept -> DescriptorSets&
{
    if ( this != &other )
    {
        this->free( );
        settings_        = std::move( other.settings_ );
        free_to_         = std::exchange( other.free_to_, { } );
        descriptor_sets_ = std::exchange( other.descriptor_sets_, { } );
    }
    return *this;
}

DescriptorSets::~DescriptorSets( )
{
    this->free( );
}

auto DescriptorSets::create(
    Device const&          device,
    DescriptorPool const&  descriptor_pool,
    DescriptorSetsSettings settings
) -> utils::Result< DescriptorSets >
{
    auto const descriptor_set_info = vk::DescriptorSetAllocateInfo{ }
                                         .setDescriptorPool( descriptor_pool.get( ) )
                                         .setSetLayouts( settings.layouts );

    VK_CHECK( auto descriptor_sets, device.get( ).allocateDescriptorSets( descriptor_set_info ) );

    // Sets can only be returned to a pool created with `eFreeDescriptorSet`. Otherwise
    // they are reclaimed when the pool is reset or destroyed.
    auto free_to = FreeTo{ };
    if ( descriptor_pool.settings( ).flags & vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet )
    {
        free_to = FreeTo{ .device = device.get( ), .descriptor_pool = descriptor_pool.get( ) };
    }

    return DescriptorSets{ std::move( settings ), free_to, std::move( descriptor_sets ) };
}

auto DescriptorSets::get( ) const -> std::vector< vk::DescriptorSet > const&
{
    return descriptor_sets_;
}

auto DescriptorSets::get( ) -> std::vector< vk::DescriptorSet >&
{
    return descriptor_sets_;
}

auto DescriptorSets::settings( ) const -> DescriptorSetsSettings const&
{
    return settings_;
}

auto DescriptorSets::free( ) -> void
{
    if ( free_to_.device && !descriptor_sets_.empty( ) )
    {
        // vkFreeDescriptorSets always returns VK_SUCCESS.
        utils::ignore(
            free_to_.device.freeDescriptorSets( free_to_.descriptor_pool, descriptor_sets_ )
        );
    }
    descriptor_sets_.clear( );
}

} // namespace ltb::vlk
