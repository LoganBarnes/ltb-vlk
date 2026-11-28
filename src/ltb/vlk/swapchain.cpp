// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/swapchain.hpp"

// project
#include "ltb/utils/container_utils.hpp"
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device.hpp"
#include "ltb/vlk/instance.hpp"
#include "ltb/vlk/physical_device.hpp"
#include "ltb/vlk/surface.hpp"

// external
#include <spdlog/spdlog.h>

// standard
#include <ranges>

namespace ltb::vlk
{

Swapchain::Swapchain(
    SwapchainSettings        settings,
    vk::UniqueSwapchainKHR   swapchain,
    uint32 const             min_image_count,
    std::vector< vk::Image > images,
    vk::Format const         image_format
)
    : settings_( std::move( settings ) )
    , swapchain_( std::move( swapchain ) )
    , min_image_count_( min_image_count )
    , images_( std::move( images ) )
    , image_format_( image_format )
{
}

auto Swapchain::create(
    Device const&          device,
    Surface const&         surface,
    SwapchainSettings      settings,
    Swapchain const* const old
) -> utils::Result< Swapchain >
{
    auto const& physical_device = device.physical_device( );

    LTB_CHECK_VALID(
        ( 0U != settings.extent.width ) && ( 0U != settings.extent.height ),
        "a swapchain can't be 0 pixels wide or high. A minimized window has no size, so wait "
        "until it is restored"
    );

    VK_CHECK(
        auto const surface_formats,
        physical_device.get( ).getSurfaceFormatsKHR( surface.get( ) )
    );
    LTB_CHECK(
        auto const surface_format,
        utils::find_first_available( settings.preferred_surface_formats, surface_formats )
    );

    VK_CHECK(
        auto surface_present_modes,
        physical_device.get( ).getSurfacePresentModesKHR( surface.get( ) )
    );
    if ( !device.fifo_latest_ready_enabled( ) )
    {
        // The surface may report this mode, but it's only valid if the device feature is on.
        std::erase( surface_present_modes, vk::PresentModeKHR::eFifoLatestReady );
    }
    LTB_CHECK(
        auto const present_mode,
        utils::find_first_available( settings.preferred_present_modes, surface_present_modes )
    );
    spdlog::info( "Present Mode: {}", vk::to_string( present_mode ) );

    VK_CHECK(
        auto const surface_capabilities,
        physical_device.get( ).getSurfaceCapabilitiesKHR( surface.get( ) )
    );
    settings.extent = vk::Extent2D{
        std::clamp(
            settings.extent.width,
            surface_capabilities.minImageExtent.width,
            surface_capabilities.maxImageExtent.width
        ),
        std::clamp(
            settings.extent.height,
            surface_capabilities.minImageExtent.height,
            surface_capabilities.maxImageExtent.height
        ),
    };

    // Attempt triple buffering
    auto min_image_count = std::max( surface_capabilities.minImageCount, 3U );

    // Don't exceed the max (zero means no maximum).
    if ( ( surface_capabilities.maxImageCount > 0U )
         && ( min_image_count > surface_capabilities.maxImageCount ) )
    {
        min_image_count = surface_capabilities.maxImageCount;
    }
    spdlog::info( "Min Image Count: {}", min_image_count );

    auto const queue_families = physical_device.queue_families( );
    LTB_CHECK_VALID(
        queue_families.contains( vlk::QueueType::Surface ),
        "the device can't present. Create the GPU with a window (VulkanGpu::create( window ))"
    );

    auto image_sharing_mode = vk::SharingMode::eExclusive;
    if ( physical_device.unique_queue_families( ).size( ) > 1U )
    {
        image_sharing_mode = vk::SharingMode::eConcurrent;
    }
    spdlog::trace( "Swapchain image sharing: {}", to_string( image_sharing_mode ) );

    // Indices must be unique and are only used for concurrent sharing.
    auto const queue_family_indices
        = physical_device.unique_queue_families( ) | std::ranges::to< std::vector >( );

    auto const create_info
        = vk::SwapchainCreateInfoKHR{ }
              .setSurface( surface.get( ) )
              .setImageArrayLayers( 1U )
              .setImageUsage( settings.image_usage )
              .setCompositeAlpha( vk::CompositeAlphaFlagBitsKHR::eOpaque )
              .setClipped( true )
              .setImageFormat( surface_format.format )
              .setImageColorSpace( surface_format.colorSpace )
              .setPresentMode( present_mode )
              .setMinImageCount( min_image_count )
              .setImageExtent( settings.extent )
              .setPreTransform( surface_capabilities.currentTransform )
              .setImageSharingMode( image_sharing_mode )
              .setQueueFamilyIndices( queue_family_indices )
              .setOldSwapchain( ( nullptr != old ) ? old->get( ) : vk::SwapchainKHR{ } );

    VK_CHECK( auto swapchain, device.get( ).createSwapchainKHRUnique( create_info ) );
    spdlog::debug( "vk::createSwapchainKHRUnique()" );

    VK_CHECK( auto images, device.get( ).getSwapchainImagesKHR( swapchain.get( ) ) );
    spdlog::debug( "vk::getSwapchainImagesKHR()" );

    return Swapchain{
        std::move( settings ),
        std::move( swapchain ),
        min_image_count,
        std::move( images ),
        surface_format.format,
    };
}

auto Swapchain::get( ) const -> vk::SwapchainKHR const&
{
    return swapchain_.get( );
}

auto Swapchain::get( ) -> vk::SwapchainKHR&
{
    return swapchain_.get( );
}

auto Swapchain::settings( ) const -> SwapchainSettings const&
{
    return settings_;
}

auto Swapchain::min_image_count( ) const -> uint32
{
    return min_image_count_;
}

auto Swapchain::images( ) const -> std::vector< vk::Image > const&
{
    return images_;
}

auto Swapchain::images( ) -> std::vector< vk::Image >&
{
    return images_;
}

auto Swapchain::image_format( ) const -> vk::Format
{
    return image_format_;
}

} // namespace ltb::vlk
