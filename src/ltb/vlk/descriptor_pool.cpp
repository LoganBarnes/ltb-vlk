// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/descriptor_pool.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device.hpp"

// external
#include <spdlog/spdlog.h>

namespace ltb::vlk
{

DescriptorPool::DescriptorPool(
    DescriptorPoolSettings   settings,
    vk::UniqueDescriptorPool descriptor_pool
)
    : settings_( std::move( settings ) )
    , descriptor_pool_( std::move( descriptor_pool ) )
{
}

auto DescriptorPool::create( Device const& device, DescriptorPoolSettings settings )
    -> utils::Result< DescriptorPool >
{

    auto const descriptor_pool_info = vk::DescriptorPoolCreateInfo{ }
                                          .setPoolSizes( settings.pool_sizes )
                                          .setMaxSets( settings.max_sets )
                                          .setFlags( settings.flags );
    VK_CHECK(
        auto descriptor_pool,
        device.get( ).createDescriptorPoolUnique( descriptor_pool_info )
    );
    spdlog::debug( "vk::createDescriptorPoolUnique()" );

    return DescriptorPool{
        std::move( settings ),
        std::move( descriptor_pool ),
    };
}

auto DescriptorPool::get( ) const -> vk::DescriptorPool const&
{
    return descriptor_pool_.get( );
}

auto DescriptorPool::get( ) -> vk::DescriptorPool&
{
    return descriptor_pool_.get( );
}

auto DescriptorPool::settings( ) const -> DescriptorPoolSettings const&
{
    return settings_;
}

} // namespace ltb::vlk
