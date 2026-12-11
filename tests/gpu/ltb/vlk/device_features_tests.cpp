// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/device_features.hpp"

// project
#include "ltb/vlk/buffer_utils.hpp"
#include "ltb/vlk/gpu_commands.hpp"
#include "ltb/vlk/headless_gpu_fixture.hpp"

namespace ltb::vlk
{
namespace
{

/// \brief Creates a device with `bufferDeviceAddress`, a feature from a struct of its own
///        (and part of Vulkan 1.2, so every device this library supports has it).
class DeviceFeaturesGpuTest : public ::testing::Test
{
protected:
    void SetUp( ) override
    {
        auto settings = objs::VulkanGpuSettings{ };
        settings.device.extra_features.push_back(
            DeviceFeatures::enable( {
                &vk::PhysicalDeviceBufferDeviceAddressFeatures::bufferDeviceAddress,
            } )
        );

        auto gpu = objs::VulkanGpu::create( std::move( settings ) );
        if ( !gpu )
        {
            if ( gpu_is_required( ) )
            {
                FAIL( ) << "No usable Vulkan device (LTB_VLK_REQUIRE_GPU=1): "
                        << gpu.error( ).error_message( );
            }
            GTEST_SKIP( ) << "No usable Vulkan device: " << gpu.error( ).error_message( );
        }
        gpu_.emplace( std::move( gpu.value( ) ) );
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

// The address can only be asked for if the feature was enabled, and the buffer's memory
// was allocated for it. The validation layer reports either mistake, which fails the test.
TEST_F( DeviceFeaturesGpuTest, ABufferWithAddressUsageHasAnAddress )
{
    auto const buffer
        = create_mapped_buffer( gpu( ), 64U, vk::BufferUsageFlagBits::eShaderDeviceAddress );
    ASSERT_TRUE( buffer.has_value( ) ) << buffer.error( ).error_message( );

    EXPECT_NE( buffer_device_address( gpu( ).device( ), buffer->buffer( ) ), 0U );
}

// The settings (and the features in them) are kept by the device, and stay usable.
TEST_F( DeviceFeaturesGpuTest, TheDeviceKeepsItsSettings )
{
    auto const& kept = gpu( ).physical_device( ).settings( ).extra_features;

    ASSERT_EQ( kept.size( ), 1UZ );
    EXPECT_EQ(
        kept.front( ).structure_type( ),
        vk::StructureType::ePhysicalDeviceBufferDeviceAddressFeatures
    );
    EXPECT_TRUE( kept.front( ).is_enabled( 0UZ ) );
}

} // namespace
} // namespace ltb::vlk
