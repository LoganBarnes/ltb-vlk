// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/gui/imgui_context.hpp"
#include "ltb/gui/imgui_glfw.hpp"
#include "ltb/gui/imgui_vulkan.hpp"
#include "ltb/utils/types.hpp"
#include "ltb/vlk/objs/fwd.hpp"
#include "ltb/vlk/vulkan.hpp"
#include "ltb/window/fwd.hpp"

namespace ltb::gui
{

enum class DpiFontHandling
{
    /// \brief Ignore the DPI scaling and use the default font size.
    /// \note  Fonts may appear too small on high-DPI screens.
    Ignore,
    /// \brief Scale the fonts based on the primary monitor's DPI.
    Scale,
};

/// \brief Sets up ImGui to draw to a GLFW window with Vulkan. ImGui has one global
///        context, so only one of these can exist at a time.
class ImguiGlfwVulkanSetup
{
public:
    /// \brief For any GLFW window, including one this library doesn't own. `gpu` has to
    ///        have been created for the same window. Fails if `glfw_window` is null.
    static auto create(
        GLFWwindow*                          glfw_window,
        vlk::objs::VulkanGpu const&          gpu,
        vlk::objs::VulkanPresentation const& presentation,
        DpiFontHandling                      dpi_handling = DpiFontHandling::Scale
    ) -> utils::Result< ImguiGlfwVulkanSetup >;

    static auto create(
        window::GlfwWindow const&            glfw_window,
        vlk::objs::VulkanGpu const&          gpu,
        vlk::objs::VulkanPresentation const& presentation,
        DpiFontHandling                      dpi_handling = DpiFontHandling::Scale
    ) -> utils::Result< ImguiGlfwVulkanSetup >;

    static auto create(
        window::ExternalGlfwWindow const&    glfw_window,
        vlk::objs::VulkanGpu const&          gpu,
        vlk::objs::VulkanPresentation const& presentation,
        DpiFontHandling                      dpi_handling = DpiFontHandling::Scale
    ) -> utils::Result< ImguiGlfwVulkanSetup >;

    /// \brief Starts an ImGui frame. `presentation` is the one passed to `create()`; its
    ///        swapchain may have been rebuilt with a different image count since then.
    auto new_frame( vlk::objs::VulkanPresentation const& presentation ) -> void;

    auto render( vk::CommandBuffer const& command_buffer ) -> void;

private:
    ImguiGlfwVulkanSetup(
        ImguiContextHandle imgui_context,
        ImguiGlfwHandle    imgui_glfw,
        ImguiVulkanHandle  imgui_vulkan,
        uint32             min_image_count
    );

    // RAII objects that set ImGui up and tear it down again (in reverse order).
    ImguiContextHandle imgui_context_;
    ImguiGlfwHandle    imgui_glfw_;
    ImguiVulkanHandle  imgui_vulkan_;

    uint32 min_image_count_;

    // True between new_frame() and render(); a skipped render leaves the frame open.
    bool frame_open_ = false;
};

} // namespace ltb::gui
