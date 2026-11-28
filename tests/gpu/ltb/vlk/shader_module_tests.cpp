// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/shader_module.hpp"

// project
#include "ltb/utils/file_utils.hpp"
#include "ltb/utils/types.hpp"
#include "ltb/vlk/headless_gpu_fixture.hpp"
#include "ltb/vlk/ltb_vlk_config.hpp"

namespace ltb::vlk
{
namespace
{

using ShaderModuleTest = HeadlessGpuTest;

/// \brief A shader the library always compiles.
auto vertex_spirv_file( ) -> std::filesystem::path
{
    return config::spirv_dir_path( ) / "lines_2d.vert.spv";
}

TEST_F( ShaderModuleTest, LoadsSpirvFromAFile )
{
    auto const shader_module = ShaderModule::create(
        gpu( ).device( ),
        { .spirv_file = vertex_spirv_file( ), .stage = vk::ShaderStageFlagBits::eVertex }
    );
    ASSERT_TRUE( shader_module.has_value( ) ) << shader_module.error( ).error_message( );

    EXPECT_TRUE( shader_module->get( ) );
    EXPECT_EQ( shader_module->settings( ).spirv_file, vertex_spirv_file( ) );
    EXPECT_TRUE( shader_module->settings( ).spirv_code.empty( ) );
}

TEST_F( ShaderModuleTest, LoadsEmbeddedSpirvAndKeepsItInTheSettings )
{
    auto const code = utils::get_binary_file_contents< uint32 >( vertex_spirv_file( ) );
    ASSERT_TRUE( code.has_value( ) ) << code.error( ).error_message( );

    auto const shader_module = ShaderModule::create(
        gpu( ).device( ),
        { .spirv_code = code.value( ), .stage = vk::ShaderStageFlagBits::eVertex }
    );
    ASSERT_TRUE( shader_module.has_value( ) ) << shader_module.error( ).error_message( );

    EXPECT_TRUE( shader_module->get( ) );
    EXPECT_EQ( shader_module->settings( ).spirv_code, code.value( ) );
}

TEST_F( ShaderModuleTest, EmbeddedSpirvIsUsedInsteadOfTheFile )
{
    auto const code = utils::get_binary_file_contents< uint32 >( vertex_spirv_file( ) );
    ASSERT_TRUE( code.has_value( ) ) << code.error( ).error_message( );

    auto const shader_module = ShaderModule::create(
        gpu( ).device( ),
        {
            .spirv_file = "this_file_does_not_exist.spv",
            .spirv_code = code.value( ),
            .stage      = vk::ShaderStageFlagBits::eVertex,
        }
    );
    EXPECT_TRUE( shader_module.has_value( ) ) << shader_module.error( ).error_message( );
}

TEST_F( ShaderModuleTest, FailsWithoutAFileOrCode )
{
    EXPECT_FALSE( ShaderModule::create( gpu( ).device( ), { } ).has_value( ) );
}

} // namespace
} // namespace ltb::vlk
