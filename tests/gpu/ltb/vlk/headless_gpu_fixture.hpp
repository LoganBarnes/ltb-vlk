// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/vlk/objs/vulkan_gpu.hpp"

// external
#include <gtest/gtest.h>

// standard
#include <cstdlib>
#include <optional>
#include <string_view>

namespace ltb::vlk
{

/// \brief True if tests have to fail, instead of skip, when no Vulkan device is usable.
inline auto gpu_is_required( ) -> bool
{
    auto const* const require_gpu = std::getenv( "LTB_VLK_REQUIRE_GPU" );
    return ( nullptr != require_gpu ) && ( std::string_view{ require_gpu } == "1" );
}

/// \brief Creates a windowless Vulkan instance and device for each test.
///
/// Tests are skipped (not failed) when no Vulkan device is available, so this
/// suite can run anywhere. Set `LTB_VLK_REQUIRE_GPU=1` to fail instead (CI does,
/// using Mesa's lavapipe software driver, so the GPU tests can't silently stop running).
class HeadlessGpuTest : public ::testing::Test
{
protected:
    void SetUp( ) override
    {
        auto result = objs::VulkanGpu::create( );
        if ( !result )
        {
            if ( gpu_is_required( ) )
            {
                FAIL( ) << "No usable Vulkan device (LTB_VLK_REQUIRE_GPU=1): "
                        << result.error( ).error_message( );
            }
            GTEST_SKIP( ) << "No usable Vulkan device: " << result.error( ).error_message( );
        }
        gpu_.emplace( std::move( result.value( ) ) );
    }

    /// \brief Only valid once `SetUp()` has succeeded (i.e. inside a test that wasn't skipped).
    [[nodiscard( "Const getter" )]]
    auto gpu( ) -> objs::VulkanGpu&
    {
        return gpu_.value( );
    }

private:
    std::optional< objs::VulkanGpu > gpu_ = std::nullopt;
};

} // namespace ltb::vlk
