// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/objs/vulkan_compute_pipeline.hpp"

// project
#include "ltb/vlk/fail_vulkan_call.hpp"
#include "ltb/vlk/gpu_commands.hpp"
#include "ltb/vlk/headless_gpu_fixture.hpp"
#include "ltb/vlk/objs/frame_info.hpp"

// standard
#include <cstring>
#include <numeric>
#include <vector>

namespace ltb::vlk
{
namespace
{

/// \brief The push constants of `multiply_values.comp`.
struct MultiplyParameters
{
    uint32 count  = 0U;
    uint32 factor = 1U;
};

constexpr auto workgroup_size = 64U;

/// \brief A pipeline that multiplies the values in a storage buffer.
auto multiply_values_settings( ) -> objs::VulkanComputePipelineSettings
{
    return {
        .shader_module = {
            .spirv_file = test_spirv_file( "multiply_values.comp" ),
            .stage      = vk::ShaderStageFlagBits::eCompute,
        },
        .descriptor_set_count = 1U,
        .uniform_bindings = {
            vk::DescriptorSetLayoutBinding{ }
                .setBinding( 0U )
                .setDescriptorType( vk::DescriptorType::eStorageBuffer )
                .setDescriptorCount( 1U )
                .setStageFlags( vk::ShaderStageFlagBits::eCompute ),
        },
        .uniform_push_constants = {
            vk::PushConstantRange{ }
                .setStageFlags( vk::ShaderStageFlagBits::eCompute )
                .setSize( sizeof( MultiplyParameters ) ),
        },
    };
}

struct DispatchMultiply
{
    objs::VulkanComputePipeline& pipeline;
    MultiplyParameters           parameters;

    auto operator( )( vk::CommandBuffer const& commands ) const -> utils::Result< void >
    {
        pipeline.bind( commands );
        LTB_CHECK(
            pipeline.bind_descriptor_sets( { .command_buffer = commands, .frame_index = 0U } )
        );
        commands.pushConstants(
            pipeline.pipeline_layout( ).get( ),
            vk::ShaderStageFlagBits::eCompute,
            0U,
            sizeof( parameters ),
            &parameters
        );
        commands.dispatch( ( parameters.count + workgroup_size - 1U ) / workgroup_size, 1U, 1U );
        record_host_read_barrier(
            commands,
            vk::PipelineStageFlagBits::eComputeShader,
            vk::AccessFlagBits::eShaderWrite
        );
        return utils::success( );
    }
};

using VulkanComputePipelineTest = HeadlessGpuTest;

TEST_F( VulkanComputePipelineTest, RunsWithItsDescriptorSetsAndPushConstants )
{
    auto pipeline = objs::VulkanComputePipeline::create( gpu( ), multiply_values_settings( ) );
    ASSERT_TRUE( pipeline.has_value( ) ) << pipeline.error( ).error_message( );

    // More values than one workgroup handles, and more than the shader is told to change.
    constexpr auto value_count = 100U;
    auto           values      = std::vector< uint32 >( value_count );
    std::iota( values.begin( ), values.end( ), 0U );

    auto const buffer = create_mapped_buffer(
        gpu( ),
        values.size( ) * sizeof( uint32 ),
        vk::BufferUsageFlagBits::eStorageBuffer
    );
    ASSERT_TRUE( buffer.has_value( ) ) << buffer.error( ).error_message( );
    std::memcpy( buffer->mapped_data( ), values.data( ), values.size( ) * sizeof( uint32 ) );

    ASSERT_EQ( pipeline->descriptor_sets( ).get( ).size( ), 1UZ );
    write_buffer_descriptor(
        gpu( ),
        pipeline->descriptor_sets( ).get( ).front( ),
        0U,
        vk::DescriptorType::eStorageBuffer,
        buffer.value( )
    );

    constexpr auto parameters = MultiplyParameters{ .count = 90U, .factor = 3U };
    auto const     ran = run_commands( gpu( ), DispatchMultiply{ pipeline.value( ), parameters } );
    ASSERT_TRUE( ran.has_value( ) ) << ran.error( ).error_message( );

    auto results = std::vector< uint32 >( value_count );
    std::memcpy( results.data( ), buffer->mapped_data( ), results.size( ) * sizeof( uint32 ) );
    for ( auto i = 0U; i < value_count; ++i )
    {
        auto const expected = ( i < parameters.count ) ? ( i * parameters.factor ) : i;
        EXPECT_EQ( results[ i ], expected ) << "value " << i;
    }
}

TEST_F( VulkanComputePipelineTest, NeedsAtLeastOneDescriptorSet )
{
    auto settings                 = multiply_values_settings( );
    settings.descriptor_set_count = 0U;

    EXPECT_FALSE(
        objs::VulkanComputePipeline::create( gpu( ), std::move( settings ) ).has_value( )
    );
}

TEST_F( VulkanComputePipelineTest, BindingDescriptorSetsNeedsAFrameThatHasThem )
{
    auto pipeline = objs::VulkanComputePipeline::create( gpu( ), multiply_values_settings( ) );
    ASSERT_TRUE( pipeline.has_value( ) ) << pipeline.error( ).error_message( );

    // There is one descriptor set, for frame 0. The check comes before anything is recorded.
    EXPECT_FALSE( pipeline->bind_descriptor_sets( { .frame_index = 1U } ).has_value( ) );
}

/// \brief One test per Vulkan call that `VulkanComputePipeline::create` makes.
class VulkanComputePipelineFailureTest
    : public HeadlessGpuTest
    , public ::testing::WithParamInterface< char const* >
{
};

// Whatever was created before the failing call is destroyed again. If that happened in
// the wrong order, or something leaked, the validation layer would report it when the
// device is destroyed, which fails the test.
TEST_P( VulkanComputePipelineFailureTest, CreateReportsTheFailureAndCleansUp )
{
    auto const fault = FailVulkanCall{ GetParam( ) };

    auto const pipeline
        = objs::VulkanComputePipeline::create( gpu( ), multiply_values_settings( ) );

    ASSERT_FALSE( pipeline.has_value( ) );
    EXPECT_EQ( fault.times_failed( ), 1U )
        << "the call was never made, or made again after failing";
    EXPECT_NE(
        pipeline.error( ).error_message( ).find(
            vk::to_string( vk::Result::eErrorOutOfDeviceMemory )
        ),
        std::string::npos
    ) << pipeline.error( ).error_message( );
}

INSTANTIATE_TEST_SUITE_P(
    EveryVulkanCall,
    VulkanComputePipelineFailureTest,
    ::testing::Values(
        "vkCreateShaderModule",
        "vkCreateDescriptorSetLayout",
        "vkAllocateDescriptorSets",
        "vkCreatePipelineLayout",
        "vkCreateComputePipelines"
    )
);

} // namespace
} // namespace ltb::vlk
