// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/gui/imgui_glfw_vulkan_setup.hpp"

// project
#include "ltb/gui/imgui.hpp"
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/headless_surface_window.hpp"
#include "ltb/vlk/objs/vulkan_command_and_sync.hpp"
#include "ltb/vlk/objs/vulkan_presentation.hpp"
#include "ltb/window/external_glfw_window.hpp"
#include "ltb/window/glfw_context.hpp"
#include "ltb/window/glfw_utils.hpp"

namespace ltb::gui
{
namespace
{

using ImguiSetupTest = vlk::WindowSurfaceTest;

TEST_F( ImguiSetupTest, NeedsAGlfwWindow )
{
    auto const window = vlk::HeadlessSurfaceWindow{ };

    auto const gpu = vlk::objs::VulkanGpu::create( window );
    ASSERT_TRUE( gpu.has_value( ) ) << gpu.error( ).error_message( );
    auto const presentation = vlk::objs::VulkanPresentation::create( *gpu );
    ASSERT_TRUE( presentation.has_value( ) ) << presentation.error( ).error_message( );

    auto* const no_window = static_cast< GLFWwindow* >( nullptr );
    auto const  setup     = ImguiGlfwVulkanSetup::create( no_window, *gpu, *presentation );

    ASSERT_FALSE( setup.has_value( ) );
    EXPECT_NE( setup.error( ).error_message( ).find( "GLFW window" ), std::string::npos )
        << setup.error( ).error_message( );
}

/// \brief Clears the frame's swapchain image and draws ImGui's frame on top.
struct RecordImgui
{
    vlk::objs::VulkanPresentation& presentation;
    ImguiGlfwVulkanSetup&          imgui;

    auto operator( )( vlk::objs::FrameInfo const& frame ) const -> utils::Result< void >
    {
        // The render pass ends when `render_pass` goes out of scope.
        LTB_CHECK(
            auto const render_pass,
            presentation.begin_render_pass( {
                .command_buffer = frame.command_buffer,
                .image_index    = frame.image_index,
            } )
        );
        imgui.render( frame.command_buffer );
        return utils::success( );
    }
};

// Needs a display as well as a GPU, so it is skipped on machines without one. The
// fixture's windowless GPU is only used to skip the test when there is no Vulkan device.
using ImguiGlfwTest = vlk::HeadlessGpuTest;

TEST_F( ImguiGlfwTest, DrawsFramesToAGlfwWindow )
{
    auto const glfw = window::GlfwContext::create( );
    if ( !glfw || ( GLFW_FALSE == ::glfwVulkanSupported( ) ) )
    {
        GTEST_SKIP( ) << "GLFW can't create Vulkan windows here";
    }

    ::glfwWindowHint( GLFW_CLIENT_API, GLFW_NO_API );
    ::glfwWindowHint( GLFW_VISIBLE, GLFW_FALSE );
    auto const handle = window::GlfwWindowHandle{
        ::glfwCreateWindow( 320, 240, "ltb-vlk test", nullptr, nullptr ),
    };
    if ( nullptr == handle )
    {
        GTEST_SKIP( ) << "GLFW can't create a window here";
    }

    auto const window = window::ExternalGlfwWindow::create( handle.get( ) );
    ASSERT_TRUE( window.has_value( ) ) << window.error( ).error_message( );
    auto const gpu = vlk::objs::VulkanGpu::create( window.value( ) );
    ASSERT_TRUE( gpu.has_value( ) ) << gpu.error( ).error_message( );
    auto presentation = vlk::objs::VulkanPresentation::create( *gpu );
    ASSERT_TRUE( presentation.has_value( ) ) << presentation.error( ).error_message( );

    auto const image_count  = static_cast< uint32 >( presentation->swapchain( ).images( ).size( ) );
    auto       cmd_and_sync = vlk::objs::VulkanCommandAndSync::
        create( *gpu, { .frame_count = 2U, .image_count = image_count } );
    ASSERT_TRUE( cmd_and_sync.has_value( ) ) << cmd_and_sync.error( ).error_message( );

    auto imgui = ImguiGlfwVulkanSetup::create( window.value( ), *gpu, *presentation );
    ASSERT_TRUE( imgui.has_value( ) ) << imgui.error( ).error_message( );

    // Don't leave an imgui.ini file behind in the working directory.
    ImGui::GetIO( ).IniFilename = nullptr;

    auto const settings = vlk::objs::RenderFrameSettings{
        .submit_queue  = gpu->device( ).queues( ).at( vlk::QueueType::Graphics ),
        .present_queue = gpu->device( ).queues( ).at( vlk::QueueType::Surface ),
    };

    // A frame that is started but never rendered (e.g. because the swapchain was out of
    // date) is ended by the next one.
    imgui->new_frame( *presentation );

    constexpr auto frames_to_run = 4U;
    for ( auto i = 0U; i < frames_to_run; ++i )
    {
        imgui->new_frame( *presentation );
        ImGui::Begin( "Test window" );
        ImGui::TextUnformatted( "Drawn by a test" );
        ImGui::End( );

        auto const status = cmd_and_sync->render_frame(
            presentation->swapchain( ),
            settings,
            RecordImgui{ presentation.value( ), imgui.value( ) }
        );
        ASSERT_TRUE( status.has_value( ) )
            << "frame " << i << ": " << status.error( ).error_message( );

        if ( vlk::objs::SwapchainStatus::NeedsRebuild == status.value( ) )
        {
            auto const rebuilt
                = presentation->rebuild( *gpu, { .rebuild = vlk::objs::Rebuild::Always } );
            ASSERT_TRUE( rebuilt.has_value( ) ) << rebuilt.error( ).error_message( );
        }
    }

    // The GPU has to be done before the objects above are destroyed.
    EXPECT_EQ( gpu->device( ).get( ).waitIdle( ), vk::Result::eSuccess );
}

} // namespace
} // namespace ltb::gui
