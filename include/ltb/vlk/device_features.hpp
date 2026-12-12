// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/utils/types.hpp"
#include "ltb/vlk/vulkan.hpp"

// standard
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <vector>

namespace ltb::vlk
{

/// \brief Features to enable from one of Vulkan's feature structs (the ones that extend
///        `vk::PhysicalDeviceFeatures2`), for features without a setting of their own:
///
/// \code
/// settings.extra_features.push_back( vlk::DeviceFeatures::enable( {
///     &vk::PhysicalDeviceRayTracingPipelineFeaturesKHR::rayTracingPipeline,
/// } ) );
/// \endcode
///
/// It holds its own copy of the struct, so it can be copied and stored like any value.
class DeviceFeatures
{
public:
    /// \brief The given features of `FeatureStruct`, which is worked out from them.
    template < typename FeatureStruct >
    static auto enable( std::initializer_list< vk::Bool32 FeatureStruct::* > features )
        -> DeviceFeatures
    {
        auto const example = FeatureStruct{ };
        auto const start   = reinterpret_cast< char const* >( &example );

        auto offsets = std::vector< std::size_t >{ };
        for ( auto const feature : features )
        {
            auto const position = reinterpret_cast< char const* >( &( example.*feature ) );
            offsets.push_back( static_cast< std::size_t >( position - start ) );
        }
        return DeviceFeatures{ example.sType, sizeof( FeatureStruct ), offsets };
    }

    /// \brief Which struct the features belong to.
    [[nodiscard( "Const getter" )]]
    auto structure_type( ) const -> vk::StructureType;

    /// \brief How many features the struct has room for. A struct that ends in padding has
    ///        one more than it declares, which is never enabled.
    [[nodiscard( "Const getter" )]]
    auto feature_count( ) const -> std::size_t;

    /// \brief Whether the feature at `index` (in the order the struct declares them) is on.
    [[nodiscard( "Const getter" )]]
    auto is_enabled( std::size_t index ) const -> bool;

    /// \brief The same struct with every feature off, for Vulkan to fill in.
    [[nodiscard( "Const computation" )]]
    auto cleared( ) const -> DeviceFeatures;

    /// \brief Sets the struct's `pNext` and returns a pointer to the struct, which is how
    ///        a list of them is chained together. The pointer is valid until this object
    ///        is moved or destroyed.
    auto chain_in_front_of( void* next ) -> void*;

private:
    DeviceFeatures(
        vk::StructureType                 structure_type,
        std::size_t                       struct_size,
        std::vector< std::size_t > const& enabled_offsets
    );

    /// \brief The struct's bytes. Everything but its type and enabled features is zero.
    std::vector< std::byte > bytes_;
};

/// \brief The index of the first feature that is enabled in `requested` but not in
///        `supported` (the same struct, as a GPU reported it), if there is one.
[[nodiscard( "Const computation" )]]
auto first_unsupported_feature( DeviceFeatures const& requested, DeviceFeatures const& supported )
    -> std::optional< std::size_t >;

} // namespace ltb::vlk
