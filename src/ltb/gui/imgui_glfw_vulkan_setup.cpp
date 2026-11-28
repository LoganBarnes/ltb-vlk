// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/gui/imgui_glfw_vulkan_setup.hpp"

// project
#include "ltb/vlk/objs/vulkan_gpu.hpp"
#include "ltb/vlk/objs/vulkan_presentation.hpp"
#include "ltb/window/external_glfw_window.hpp"
#include "ltb/window/glfw_window.hpp"

// external
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <imgui_impl_glfw.h>
#include <imgui_impl_vulkan.h>

namespace ltb::gui
{

ImguiGlfwVulkanSetup::ImguiGlfwVulkanSetup(
    ImguiContextHandle imgui_context,
    ImguiGlfwHandle    imgui_glfw,
    ImguiVulkanHandle  imgui_vulkan,
    uint32 const       min_image_count
)
    : imgui_context_( std::move( imgui_context ) )
    , imgui_glfw_( std::move( imgui_glfw ) )
    , imgui_vulkan_( std::move( imgui_vulkan ) )
    , min_image_count_( min_image_count )
{
}

auto ImguiGlfwVulkanSetup::create(
    window::GlfwWindow const&            glfw_window,
    vlk::objs::VulkanGpu const&          gpu,
    vlk::objs::VulkanPresentation const& presentation,
    DpiFontHandling const                dpi_handling
) -> utils::Result< ImguiGlfwVulkanSetup >
{
    return ImguiGlfwVulkanSetup::create( glfw_window.get( ), gpu, presentation, dpi_handling );
}

auto ImguiGlfwVulkanSetup::create(
    window::ExternalGlfwWindow const&    glfw_window,
    vlk::objs::VulkanGpu const&          gpu,
    vlk::objs::VulkanPresentation const& presentation,
    DpiFontHandling const                dpi_handling
) -> utils::Result< ImguiGlfwVulkanSetup >
{
    return ImguiGlfwVulkanSetup::create( glfw_window.get( ), gpu, presentation, dpi_handling );
}

auto ImguiGlfwVulkanSetup::create(
    GLFWwindow* const                    glfw_window,
    vlk::objs::VulkanGpu const&          gpu,
    vlk::objs::VulkanPresentation const& presentation,
    DpiFontHandling const                dpi_handling
) -> utils::Result< ImguiGlfwVulkanSetup >
{
    LTB_CHECK_VALID( nullptr != glfw_window, "ImGui needs a GLFW window to draw to" );

    LTB_CHECK( auto imgui_context, gui::initialize_imgui_context( ) );
    LTB_CHECK( auto imgui_glfw, gui::initialize_imgui_glfw( glfw_window ) );
    LTB_CHECK( auto imgui_vulkan, gui::initialize_imgui_vulkan( gpu, presentation ) );

    auto& io = ImGui::GetIO( );
    io.ConfigFlags |= ::ImGuiConfigFlags_DockingEnable;

    if ( dpi_handling == DpiFontHandling::Scale )
    {
        // Scale fonts by the window's current content scale, and keep them scaled if the
        // window moves to a monitor with a different DPI.
        auto content_scale = glm::vec2( 1.0F );
        ::glfwGetWindowContentScale( glfw_window, &content_scale.x, &content_scale.y );

        ImGui::GetStyle( ).FontScaleDpi = content_scale.x;
        io.ConfigDpiScaleFonts          = true;
    }

    return ImguiGlfwVulkanSetup{
        std::move( imgui_context ),
        std::move( imgui_glfw ),
        std::move( imgui_vulkan ),
        presentation.swapchain( ).min_image_count( ),
    };
}

auto ImguiGlfwVulkanSetup::new_frame( vlk::objs::VulkanPresentation const& presentation ) -> void
{
    if ( frame_open_ )
    {
        // The previous frame was never rendered (e.g. the swapchain was out of date).
        ImGui::EndFrame( );
    }

    if ( presentation.swapchain( ).min_image_count( ) != min_image_count_ )
    {
        min_image_count_ = presentation.swapchain( ).min_image_count( );
        ::ImGui_ImplVulkan_SetMinImageCount( min_image_count_ );
    }

    ::ImGui_ImplVulkan_NewFrame( );
    ::ImGui_ImplGlfw_NewFrame( );
    ImGui::NewFrame( );
    frame_open_ = true;
}

auto ImguiGlfwVulkanSetup::render( vk::CommandBuffer const& command_buffer ) -> void
{
    ImGui::Render( );
    frame_open_ = false;
    ::ImGui_ImplVulkan_RenderDrawData( ImGui::GetDrawData( ), command_buffer );
}

} // namespace ltb::gui
