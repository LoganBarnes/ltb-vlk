// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/objs/vulkan_buffers.hpp"

// project
#include "ltb/vlk/headless_gpu_fixture.hpp"

namespace ltb::vlk
{
namespace
{

using VulkanBuffersTest = HeadlessGpuTest;

constexpr auto memory_properties
    = vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent;

auto const valid_buffer = BufferSettings{
    .size  = 64U,
    .usage = vk::BufferUsageFlagBits::eUniformBuffer,
};

TEST_F( VulkanBuffersTest, CreatesOneRangePerBuffer )
{
    auto const buffers = objs::VulkanBuffers::create(
        gpu( ),
        {
            .buffers           = { valid_buffer, valid_buffer },
            .memory_properties = memory_properties,
        }
    );
    ASSERT_TRUE( buffers.has_value( ) ) << buffers.error( ).error_message( );

    EXPECT_EQ( buffers->buffers( ).size( ), 2U );
    EXPECT_EQ( buffers->layout( ).ranges.size( ), 2U );
}

TEST_F( VulkanBuffersTest, FailsIfAnyBufferIsInvalid )
{
    // Concurrent sharing without queue families is rejected before reaching Vulkan.
    auto const invalid_buffer = BufferSettings{
        .size         = 64U,
        .usage        = vk::BufferUsageFlagBits::eUniformBuffer,
        .sharing_mode = vk::SharingMode::eConcurrent,
    };

    EXPECT_FALSE(
        objs::VulkanBuffers::create(
            gpu( ),
            {
                .buffers           = { valid_buffer, invalid_buffer },
                .memory_properties = memory_properties,
            }
        )
            .has_value( )
    );
}

TEST_F( VulkanBuffersTest, FailsWithoutBuffers )
{
    EXPECT_FALSE(
        objs::VulkanBuffers::create( gpu( ), { .memory_properties = memory_properties } )
            .has_value( )
    );
}

} // namespace
} // namespace ltb::vlk
