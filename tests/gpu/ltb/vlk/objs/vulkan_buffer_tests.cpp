// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/objs/vulkan_buffer.hpp"

// project
#include "ltb/vlk/fail_vulkan_call.hpp"
#include "ltb/vlk/headless_gpu_fixture.hpp"

namespace ltb::vlk
{
namespace
{

/// \brief A small buffer that is mapped, so creating it makes every Vulkan call
///        `VulkanBuffer::create` can make.
auto mapped_buffer_settings( ) -> objs::VulkanBufferSettings
{
    return {
        .layout       = { .total_size = 64U },
        .buffer_usage = vk::BufferUsageFlagBits::eUniformBuffer,
        .memory_properties
        = vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent,
        .store_mapped_value = true,
    };
}

using VulkanBufferTest = HeadlessGpuTest;

TEST_F( VulkanBufferTest, CreatesAMappedBuffer )
{
    auto const buffer = objs::VulkanBuffer::create( gpu( ), mapped_buffer_settings( ) );
    ASSERT_TRUE( buffer.has_value( ) ) << buffer.error( ).error_message( );

    EXPECT_TRUE( buffer->buffer( ).get( ) );
    EXPECT_TRUE( buffer->memory( ).get( ) );
    EXPECT_NE( buffer->mapped_data( ), nullptr );
    EXPECT_EQ( buffer->layout( ).total_size, 64U );
}

TEST_F( VulkanBufferTest, IsNotMappedUnlessAskedFor )
{
    auto settings               = mapped_buffer_settings( );
    settings.store_mapped_value = false;

    auto const buffer = objs::VulkanBuffer::create( gpu( ), std::move( settings ) );
    ASSERT_TRUE( buffer.has_value( ) ) << buffer.error( ).error_message( );

    EXPECT_EQ( buffer->mapped_data( ), nullptr );
}

/// \brief One test per Vulkan call that `VulkanBuffer::create` makes.
class VulkanBufferFailureTest
    : public HeadlessGpuTest
    , public ::testing::WithParamInterface< char const* >
{
};

// Whatever was created before the failing call is destroyed again. If that happened in
// the wrong order, or something leaked, the validation layer would report it when the
// device is destroyed, which fails the test.
TEST_P( VulkanBufferFailureTest, CreateReportsTheFailureAndCleansUp )
{
    auto const fault = FailVulkanCall{ GetParam( ), vk::Result::eErrorOutOfDeviceMemory };

    auto const buffer = objs::VulkanBuffer::create( gpu( ), mapped_buffer_settings( ) );

    ASSERT_FALSE( buffer.has_value( ) );
    EXPECT_EQ( fault.times_failed( ), 1U )
        << "the call was never made, or made again after failing";
    EXPECT_NE(
        buffer.error( ).error_message( ).find(
            vk::to_string( vk::Result::eErrorOutOfDeviceMemory )
        ),
        std::string::npos
    ) << buffer.error( ).error_message( );
}

INSTANTIATE_TEST_SUITE_P(
    EveryVulkanCall,
    VulkanBufferFailureTest,
    ::testing::Values( "vkCreateBuffer", "vkAllocateMemory", "vkBindBufferMemory", "vkMapMemory" )
);

TEST_F( VulkanBufferTest, WorksAgainOnceTheFaultIsGone )
{
    {
        auto const fault = FailVulkanCall{ "vkAllocateMemory" };
        EXPECT_FALSE(
            objs::VulkanBuffer::create( gpu( ), mapped_buffer_settings( ) ).has_value( )
        );
    }

    auto const buffer = objs::VulkanBuffer::create( gpu( ), mapped_buffer_settings( ) );
    EXPECT_TRUE( buffer.has_value( ) ) << buffer.error( ).error_message( );
}

} // namespace
} // namespace ltb::vlk
