// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/vlk/device_memory.hpp"
#include "ltb/vlk/framebuffer.hpp"
#include "ltb/vlk/image.hpp"
#include "ltb/vlk/image_view.hpp"
#include "ltb/vlk/objs/vulkan_gpu.hpp"
#include "ltb/vlk/objs/vulkan_image.hpp"
#include "ltb/vlk/render_pass.hpp"
#include "ltb/vlk/swapchain.hpp"

// external
#include <glm/glm.hpp>

// standard
#include <optional>

namespace ltb::vlk::objs
{

enum class ExtentMode
{
    FromSurface,
    Custom,
};

struct VulkanPresentationSettings
{
    ExtentMode         extent_mode = ExtentMode::FromSurface;
    SwapchainSettings  swapchain   = { };
    RenderPassSettings render_pass = { };
};

enum class Rebuild
{
    Always,
    IfSizeChanged,
};

struct VulkanPresentationRebuildSettings
{
    Rebuild           rebuild     = Rebuild::IfSizeChanged;
    ExtentMode        extent_mode = ExtentMode::FromSurface;
    SwapchainSettings swapchain   = { };
};

struct BeginRenderPassSettings
{
    vk::CommandBuffer const& command_buffer;
    uint32                   image_index       = std::numeric_limits< uint32 >::max( );
    glm::vec4                color_clear_value = glm::vec4( 0.0F, 0.0F, 0.0F, 1.0F );
    float32                  depth_clear_value = 1.0F;

    std::optional< vk::Rect2D >   render_area = std::nullopt;
    std::optional< vk::Viewport > viewport    = std::nullopt;
    std::optional< vk::Rect2D >   scissor     = std::nullopt;
};

/// \brief Everything needed to render to a window: the swapchain, its image views, an
///        optional depth buffer, the render pass and one framebuffer per swapchain image.
class VulkanPresentation
{
public:
    /// \brief `gpu` has to have been created with a window.
    static auto create( VulkanGpu const& gpu, VulkanPresentationSettings settings = { } )
        -> utils::Result< VulkanPresentation >;

    /// \brief Recreates the swapchain and everything built on it (e.g. after a resize). The
    ///        render pass is kept. Does nothing while the window is minimized.
    /// \details Waits for the device to be idle first. If this fails, the old swapchain may
    ///          already have been retired, so stop rendering and report the error.
    auto rebuild( VulkanGpu const& gpu, VulkanPresentationRebuildSettings settings )
        -> utils::Result< void >;

    auto begin_render_pass( BeginRenderPassSettings const& settings ) -> utils::Result< void >;

    [[nodiscard( "Const getter" )]]
    auto swapchain( ) const -> Swapchain const&;
    auto swapchain( ) -> Swapchain&;

    [[nodiscard( "Const getter" )]]
    auto swapchain_image_views( ) const -> std::vector< ImageView > const&;

    [[nodiscard( "Const getter" )]]
    auto render_pass( ) const -> RenderPass const&;
    auto render_pass( ) -> RenderPass&;

    [[nodiscard( "Const getter" )]]
    auto framebuffers( ) const -> std::vector< Framebuffer > const&;

private:
    /// \brief The swapchain and everything that has to be recreated with it. Declared in
    ///        dependency order, so the members are destroyed in reverse.
    struct Targets
    {
        Swapchain                    swapchain;
        std::vector< ImageView >     swapchain_image_views;
        std::optional< VulkanImage > depth_image;
        std::optional< ImageView >   depth_image_view;
        std::vector< Framebuffer >   framebuffers;
    };

    VulkanPresentation( RenderPass render_pass, Targets targets );

    /// \brief Builds the image views, depth buffer and framebuffers for `swapchain`.
    static auto
    create_targets( VulkanGpu const& gpu, Swapchain swapchain, RenderPass const& render_pass )
        -> utils::Result< Targets >;

    // The framebuffers in `targets_` use the render pass, so it is declared first.
    RenderPass render_pass_;
    Targets    targets_;
};

} // namespace ltb::vlk::objs
