// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/rt/ray_tracing_pipeline.hpp"

// external
#include <gtest/gtest.h>

namespace ltb::vlk
{
namespace
{

TEST( ShaderBindingTableLayoutTest, EachKindOfShaderStartsAtTheBaseAlignment )
{
    // The sizes most devices report.
    constexpr auto sizes = ShaderGroupHandleSizes{
        .handle_size      = 32U,
        .handle_alignment = 32U,
        .base_alignment   = 64U,
    };

    auto const layout = compute_shader_binding_table_layout( sizes, 2U, 3U );

    EXPECT_EQ( layout.stride, 32U );

    EXPECT_EQ( layout.ray_generation.offset, 0U );
    EXPECT_EQ( layout.ray_generation.size, 32U );

    EXPECT_EQ( layout.miss.offset, 64U );
    EXPECT_EQ( layout.miss.size, 64U );

    EXPECT_EQ( layout.hit.offset, 128U );
    EXPECT_EQ( layout.hit.size, 96U );

    EXPECT_EQ( layout.total_size, 224U );
}

TEST( ShaderBindingTableLayoutTest, HandlesAreSpacedByTheirAlignment )
{
    constexpr auto sizes = ShaderGroupHandleSizes{
        .handle_size      = 20U,
        .handle_alignment = 16U,
        .base_alignment   = 16U,
    };

    auto const layout = compute_shader_binding_table_layout( sizes, 1U, 2U );

    EXPECT_EQ( layout.stride, 32U );

    // The ray generation part is as big as its stride, which Vulkan requires.
    EXPECT_EQ( layout.ray_generation.size, layout.stride );

    EXPECT_EQ( layout.miss.offset, 32U );
    EXPECT_EQ( layout.miss.size, 32U );
    EXPECT_EQ( layout.hit.offset, 64U );
    EXPECT_EQ( layout.hit.size, 64U );
    EXPECT_EQ( layout.total_size, 128U );
}

TEST( ShaderBindingTableLayoutTest, WorksWithoutAlignments )
{
    constexpr auto sizes = ShaderGroupHandleSizes{ .handle_size = 24U };

    auto const layout = compute_shader_binding_table_layout( sizes, 1U, 1U );

    EXPECT_EQ( layout.stride, 24U );
    EXPECT_EQ( layout.miss.offset, 24U );
    EXPECT_EQ( layout.hit.offset, 48U );
    EXPECT_EQ( layout.total_size, 72U );
}

} // namespace
} // namespace ltb::vlk
