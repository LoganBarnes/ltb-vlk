// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/utils/result.hpp"
#include "ltb/utils/types.hpp"
#include "ltb/vlk/fwd.hpp"
#include "ltb/vlk/vulkan.hpp"

namespace ltb::vlk
{

struct SwapchainSettings
{
    vk::Extent2D extent = { 0U, 0U };

    std::vector< vk::PresentModeKHR > preferred_present_modes = {
        vk::PresentModeKHR::eFifoLatestReady,
        vk::PresentModeKHR::eFifo,
    };

    std::vector< vk::SurfaceFormatKHR > preferred_surface_formats = {
        { vk::Format::eB8G8R8A8Unorm, vk::ColorSpaceKHR::eSrgbNonlinear },
    };

    /// \brief How the swapchain images will be used. Add `eTransferSrc`
    ///        to allow rendered images to be copied (e.g. screenshots).
    vk::ImageUsageFlags image_usage = vk::ImageUsageFlagBits::eColorAttachment;
};

class Swapchain
{
public:
    /// \brief Creates a swapchain for `surface`.
    ///
    /// To recreate a swapchain (e.g. after a resize), pass the current one as `old`. It is
    /// given to Vulkan as `oldSwapchain` and should be replaced by the returned swapchain:
    /// `swapchain = std::move( new_swapchain )`. The caller must make sure the GPU is done
    /// with the old swapchain's images first (e.g. `device.waitIdle()`), and must recreate
    /// anything built on those images (image views, framebuffers).
    /// On failure, `old` and its images are left unchanged.
    static auto create(
        Device const&     device,
        Surface const&    surface,
        SwapchainSettings settings,
        Swapchain const*  old = nullptr
    ) -> utils::Result< Swapchain >;

    [[nodiscard( "Const getter" )]]
    auto get( ) const -> vk::SwapchainKHR const&;
    auto get( ) -> vk::SwapchainKHR&;

    [[nodiscard( "Const getter" )]]
    auto settings( ) const -> SwapchainSettings const&;

    [[nodiscard( "Const getter" )]]
    auto min_image_count( ) const -> uint32;

    [[nodiscard( "Const getter" )]]
    auto images( ) const -> std::vector< vk::Image > const&;
    auto images( ) -> std::vector< vk::Image >&;

    [[nodiscard( "Const getter" )]]
    auto image_format( ) const -> vk::Format;

private:
    Swapchain(
        SwapchainSettings        settings,
        vk::UniqueSwapchainKHR   swapchain,
        uint32                   min_image_count,
        std::vector< vk::Image > images,
        vk::Format               image_format
    );

    SwapchainSettings        settings_;
    vk::UniqueSwapchainKHR   swapchain_;
    uint32                   min_image_count_;
    std::vector< vk::Image > images_;
    vk::Format               image_format_;
};

} // namespace ltb::vlk
