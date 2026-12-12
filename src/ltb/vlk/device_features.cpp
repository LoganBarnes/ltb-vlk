// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/device_features.hpp"

// standard
#include <cstring>

namespace ltb::vlk
{
namespace
{

// Every feature struct starts like `VkBaseOutStructure`, followed by one flag per feature.
constexpr auto next_offset    = offsetof( VkBaseOutStructure, pNext );
constexpr auto features_start = sizeof( VkBaseOutStructure );
constexpr auto feature_size   = sizeof( VkBool32 );

} // namespace

DeviceFeatures::DeviceFeatures(
    vk::StructureType const           structure_type,
    std::size_t const                 struct_size,
    std::vector< std::size_t > const& enabled_offsets
)
    : bytes_( struct_size )
{
    std::memcpy( bytes_.data( ), &structure_type, sizeof( structure_type ) );

    constexpr auto enabled = VkBool32{ VK_TRUE };
    for ( auto const offset : enabled_offsets )
    {
        std::memcpy( bytes_.data( ) + offset, &enabled, feature_size );
    }
}

auto DeviceFeatures::structure_type( ) const -> vk::StructureType
{
    auto type = vk::StructureType{ };
    std::memcpy( &type, bytes_.data( ), sizeof( type ) );
    return type;
}

auto DeviceFeatures::feature_count( ) const -> std::size_t
{
    return ( bytes_.size( ) - features_start ) / feature_size;
}

auto DeviceFeatures::is_enabled( std::size_t const index ) const -> bool
{
    if ( index >= this->feature_count( ) )
    {
        return false;
    }
    auto feature = VkBool32{ VK_FALSE };
    std::memcpy(
        &feature,
        bytes_.data( ) + features_start + ( index * feature_size ),
        feature_size
    );
    return VK_FALSE != feature;
}

auto DeviceFeatures::cleared( ) const -> DeviceFeatures
{
    return DeviceFeatures{ this->structure_type( ), bytes_.size( ), { } };
}

auto DeviceFeatures::chain_in_front_of( void* const next ) -> void*
{
    std::memcpy( bytes_.data( ) + next_offset, &next, sizeof( next ) );
    return bytes_.data( );
}

auto first_unsupported_feature( DeviceFeatures const& requested, DeviceFeatures const& supported )
    -> std::optional< std::size_t >
{
    auto const feature_count = requested.feature_count( );
    for ( auto index = 0UZ; index < feature_count; ++index )
    {
        if ( requested.is_enabled( index ) && !supported.is_enabled( index ) )
        {
            return index;
        }
    }
    return std::nullopt;
}

} // namespace ltb::vlk
