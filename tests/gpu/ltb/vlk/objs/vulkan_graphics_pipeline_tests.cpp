// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/objs/vulkan_graphics_pipeline.hpp"

// project
#include "ltb/vlk/fail_vulkan_call.hpp"
#include "ltb/vlk/headless_gpu_fixture.hpp"
#include "ltb/vlk/objs/frame_info.hpp"
#include "ltb/vlk/offscreen_target.hpp"

// standard
#include <algorithm>
#include <cstring>
#include <optional>

namespace ltb::vlk
{
namespace
{

constexpr auto target_extent = vk::Extent2D{ 16U, 8U };

/// \brief A pipeline that fills the viewport with the color in a uniform buffer.
auto solid_color_settings( ) -> objs::VulkanGraphicsPipelineSettings
{
    auto pipeline = GraphicsPipelineSettings{ };
    pipeline.rasterizer.setCullMode( vk::CullModeFlagBits::eNone );
    pipeline.depth_stencil = std::nullopt;

    return {
        .shader_modules = {
            {
                .spirv_file = test_spirv_file( "fullscreen.vert" ),
                .stage      = vk::ShaderStageFlagBits::eVertex,
            },
            {
                .spirv_file = test_spirv_file( "solid_color.frag" ),
                .stage      = vk::ShaderStageFlagBits::eFragment,
            },
        },
        .descriptor_set_count = 1U,
        .uniform_binding_sets = { {
            vk::DescriptorSetLayoutBinding{ }
                .setBinding( 0U )
                .setDescriptorType( vk::DescriptorType::eUniformBuffer )
                .setDescriptorCount( 1U )
                .setStageFlags( vk::ShaderStageFlagBits::eFragment ),
        } },
        .pipeline = std::move( pipeline ),
    };
}

/// \brief Draws one triangle that covers the viewport.
struct DrawFullscreen
{
    objs::VulkanGraphicsPipeline& pipeline;

    auto operator( )( vk::CommandBuffer const& commands ) const -> utils::Result< void >
    {
        pipeline.bind( commands );
        LTB_CHECK(
            pipeline.bind_descriptor_sets( { .command_buffer = commands, .frame_index = 0U } )
        );
        commands.draw( 3U, 1U, 0U, 0U );
        return utils::success( );
    }
};

class VulkanGraphicsPipelineTest : public HeadlessGpuTest
{
protected:
    void SetUp( ) override
    {
        HeadlessGpuTest::SetUp( );
        if ( IsSkipped( ) || HasFatalFailure( ) )
        {
            return;
        }
        auto target = OffscreenTarget::create( gpu( ), target_extent );
        ASSERT_TRUE( target.has_value( ) ) << target.error( ).error_message( );
        target_.emplace( std::move( target.value( ) ) );
    }

    auto target( ) -> OffscreenTarget&
    {
        return target_.value( );
    }

private:
    std::optional< OffscreenTarget > target_ = std::nullopt;
};

TEST_F( VulkanGraphicsPipelineTest, DrawsWithTheUniformsInItsDescriptorSets )
{
    auto pipeline = objs::VulkanGraphicsPipeline::
        create( gpu( ), target( ).render_pass, solid_color_settings( ) );
    ASSERT_TRUE( pipeline.has_value( ) ) << pipeline.error( ).error_message( );

    constexpr auto color = glm::vec4( 1.0F, 0.0F, 1.0F, 1.0F );
    auto const     uniforms
        = create_mapped_buffer( gpu( ), sizeof( color ), vk::BufferUsageFlagBits::eUniformBuffer );
    ASSERT_TRUE( uniforms.has_value( ) ) << uniforms.error( ).error_message( );
    std::memcpy( uniforms->mapped_data( ), &color, sizeof( color ) );

    ASSERT_EQ( pipeline->descriptor_sets( ).size( ), 1UZ );
    ASSERT_EQ( pipeline->descriptor_sets( ).front( ).get( ).size( ), 1UZ );
    write_buffer_descriptor(
        gpu( ),
        pipeline->descriptor_sets( ).front( ).get( ).front( ),
        0U,
        vk::DescriptorType::eUniformBuffer,
        uniforms.value( )
    );

    constexpr auto black = glm::vec4( 0.0F, 0.0F, 0.0F, 1.0F );

    // Without drawing, only the clear color is there (so the check below means something).
    auto const cleared = target( ).render( gpu( ), black, DrawNothing{ } );
    ASSERT_TRUE( cleared.has_value( ) ) << cleared.error( ).error_message( );
    EXPECT_EQ(
        std::ranges::count( cleared.value( ), glm::u8vec4( 0, 0, 0, 255 ) ),
        cleared->size( )
    );

    auto const drawn = target( ).render( gpu( ), black, DrawFullscreen{ pipeline.value( ) } );
    ASSERT_TRUE( drawn.has_value( ) ) << drawn.error( ).error_message( );
    EXPECT_EQ(
        std::ranges::count( drawn.value( ), glm::u8vec4( 255, 0, 255, 255 ) ),
        drawn->size( )
    ) << "every pixel should have the uniform buffer's color";
}

TEST_F( VulkanGraphicsPipelineTest, NeedsAtLeastOneShader )
{
    auto settings           = solid_color_settings( );
    settings.shader_modules = { };

    EXPECT_FALSE(
        objs::VulkanGraphicsPipeline::create( gpu( ), target( ).render_pass, std::move( settings ) )
            .has_value( )
    );
}

TEST_F( VulkanGraphicsPipelineTest, NeedsAtLeastOneDescriptorSet )
{
    auto settings                 = solid_color_settings( );
    settings.descriptor_set_count = 0U;

    EXPECT_FALSE(
        objs::VulkanGraphicsPipeline::create( gpu( ), target( ).render_pass, std::move( settings ) )
            .has_value( )
    );
}

TEST_F( VulkanGraphicsPipelineTest, ViewportsCantBeGivenWithAViewportState )
{
    auto settings               = solid_color_settings( );
    settings.pipeline.viewports = { vk::Viewport{ }.setWidth( 1.0F ).setHeight( 1.0F ) };

    auto const pipeline = objs::VulkanGraphicsPipeline::
        create( gpu( ), target( ).render_pass, std::move( settings ) );
    ASSERT_FALSE( pipeline.has_value( ) );
    EXPECT_NE( pipeline.error( ).error_message( ).find( "viewport_state" ), std::string::npos )
        << pipeline.error( ).error_message( );
}

TEST_F( VulkanGraphicsPipelineTest, NeedsOneBlendStatePerColorAttachment )
{
    // The target's render pass has one color attachment.
    auto settings                             = solid_color_settings( );
    settings.pipeline.color_blend_attachments = std::vector(
        2UZ,
        vk::PipelineColorBlendAttachmentState{ }.setColorWriteMask(
            vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG
            | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA
        )
    );

    EXPECT_FALSE(
        objs::VulkanGraphicsPipeline::create( gpu( ), target( ).render_pass, std::move( settings ) )
            .has_value( )
    );
}

TEST_F( VulkanGraphicsPipelineTest, BindingDescriptorSetsNeedsAFrameThatHasThem )
{
    auto pipeline = objs::VulkanGraphicsPipeline::
        create( gpu( ), target( ).render_pass, solid_color_settings( ) );
    ASSERT_TRUE( pipeline.has_value( ) ) << pipeline.error( ).error_message( );

    // There is one descriptor set, for frame 0. The check comes before anything is recorded.
    EXPECT_FALSE( pipeline->bind_descriptor_sets( { .frame_index = 1U } ).has_value( ) );
}

/// \brief One test per Vulkan call that `VulkanGraphicsPipeline::create` makes.
class VulkanGraphicsPipelineFailureTest
    : public VulkanGraphicsPipelineTest
    , public ::testing::WithParamInterface< char const* >
{
};

// Whatever was created before the failing call is destroyed again. If that happened in
// the wrong order, or something leaked, the validation layer would report it when the
// device is destroyed, which fails the test.
TEST_P( VulkanGraphicsPipelineFailureTest, CreateReportsTheFailureAndCleansUp )
{
    auto const fault = FailVulkanCall{ GetParam( ) };

    auto const pipeline = objs::VulkanGraphicsPipeline::
        create( gpu( ), target( ).render_pass, solid_color_settings( ) );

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
    VulkanGraphicsPipelineFailureTest,
    ::testing::Values(
        "vkCreateShaderModule",
        "vkCreateDescriptorSetLayout",
        "vkAllocateDescriptorSets",
        "vkCreatePipelineLayout",
        "vkCreateGraphicsPipelines"
    )
);

} // namespace
} // namespace ltb::vlk
