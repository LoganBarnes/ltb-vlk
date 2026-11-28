// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/objs/vulkan_gpu.hpp"

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/graphics_pipeline.hpp"
#include "ltb/window/window.hpp"

// external
#include <spdlog/spdlog.h>

// standard
#include <string_view>

namespace ltb::vlk::objs
{

namespace
{

/// \brief Presentation extensions require a surface so they can't be enabled without one.
struct IsPresentationExtension
{
    auto operator( )( char const* const extension ) const -> bool
    {
        auto const name = std::string_view{ extension };
        return ( name == VK_KHR_SWAPCHAIN_EXTENSION_NAME )
            || ( name == VK_KHR_PRESENT_MODE_FIFO_LATEST_READY_EXTENSION_NAME );
    }
};

} // namespace

VulkanGpu::VulkanGpu(
    Instance                 instance,
    std::optional< Surface > surface,
    Device                   device,
    DescriptorPool           descriptor_pool
)
    : instance_( std::move( instance ) )
    , surface_( std::move( surface ) )
    , device_( std::move( device ) )
    , descriptor_pool_( std::move( descriptor_pool ) )
{
}

auto VulkanGpu::create( VulkanGpuSettings settings ) -> utils::Result< VulkanGpu >
{
    return VulkanGpu::create( nullptr, std::move( settings ) );
}

auto VulkanGpu::create( window::Window const& window, VulkanGpuSettings settings )
    -> utils::Result< VulkanGpu >
{
    return VulkanGpu::create( &window, std::move( settings ) );
}

auto VulkanGpu::create( window::Window const* const window, VulkanGpuSettings settings )
    -> utils::Result< VulkanGpu >
{
    LTB_CHECK( auto instance, Instance::create( std::move( settings.instance ), window ) );

    auto surface = std::optional< Surface >{ };
    if ( nullptr != window )
    {
        LTB_CHECK( surface, Surface::create( instance, *window ) );
    }
    else
    {
        std::erase_if( settings.device.extensions, IsPresentationExtension{ } );
        std::erase_if( settings.device.optional_extensions, IsPresentationExtension{ } );
    }

    LTB_CHECK(
        auto physical_device,
        PhysicalDevice::create(
            instance,
            surface.has_value( ) ? &surface.value( ) : nullptr,
            std::move( settings.device )
        )
    );
    LTB_CHECK( auto device, Device::create( std::move( physical_device ) ) );
    LTB_CHECK(
        auto descriptor_pool,
        DescriptorPool::create( device, std::move( settings.descriptor_pool ) )
    );

    return VulkanGpu{
        std::move( instance ),
        std::move( surface ),
        std::move( device ),
        std::move( descriptor_pool ),
    };
}

auto VulkanGpu::instance( ) const -> Instance const&
{
    return instance_;
}

auto VulkanGpu::instance( ) -> Instance&
{
    return instance_;
}

auto VulkanGpu::has_surface( ) const -> bool
{
    return surface_.has_value( );
}

auto VulkanGpu::surface( ) const -> Surface const&
{
    return surface_.value( );
}

auto VulkanGpu::surface( ) -> Surface&
{
    return surface_.value( );
}

auto VulkanGpu::physical_device( ) const -> PhysicalDevice const&
{
    return device_.physical_device( );
}

auto VulkanGpu::device( ) const -> Device const&
{
    return device_;
}

auto VulkanGpu::device( ) -> Device&
{
    return device_;
}

auto VulkanGpu::descriptor_pool( ) const -> DescriptorPool const&
{
    return descriptor_pool_;
}

auto VulkanGpu::descriptor_pool( ) -> DescriptorPool&
{
    return descriptor_pool_;
}

} // namespace ltb::vlk::objs
