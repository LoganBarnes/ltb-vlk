// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/utils/result.hpp"
#include "ltb/vlk/fwd.hpp"
#include "ltb/vlk/vulkan.hpp"

namespace ltb::vlk
{

struct DescriptorSetsSettings
{
    std::vector< vk::DescriptorSetLayout > layouts = { };
};

/// \brief Descriptor sets allocated from a pool.
/// \details If the pool was created with `eFreeDescriptorSet`, the sets are returned to it
///          when this object is destroyed. Otherwise they are reclaimed with the pool.
///          Either way, the pool has to outlive this object.
class DescriptorSets
{
public:
    static auto create(
        Device const&          device,
        DescriptorPool const&  descriptor_pool,
        DescriptorSetsSettings settings
    ) -> utils::Result< DescriptorSets >;

    ~DescriptorSets( );

    // No copy
    DescriptorSets( DescriptorSets const& )                    = delete;
    auto operator=( DescriptorSets const& ) -> DescriptorSets& = delete;

    DescriptorSets( DescriptorSets&& other ) noexcept;
    auto operator=( DescriptorSets&& other ) noexcept -> DescriptorSets&;

    [[nodiscard( "Const getter" )]]
    auto get( ) const -> std::vector< vk::DescriptorSet > const&;
    auto get( ) -> std::vector< vk::DescriptorSet >&;

    [[nodiscard( "Const getter" )]]
    auto settings( ) const -> DescriptorSetsSettings const&;

private:
    /// \brief Where to return the sets on destruction. Null handles if they aren't returned.
    struct FreeTo
    {
        vk::Device         device          = nullptr;
        vk::DescriptorPool descriptor_pool = nullptr;
    };

    DescriptorSets(
        DescriptorSetsSettings           settings,
        FreeTo                           free_to,
        std::vector< vk::DescriptorSet > descriptor_sets
    );

    auto free( ) -> void;

    DescriptorSetsSettings           settings_;
    FreeTo                           free_to_;
    std::vector< vk::DescriptorSet > descriptor_sets_;
};

} // namespace ltb::vlk
