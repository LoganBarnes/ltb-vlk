// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/vlk/command_buffer.hpp"
#include "ltb/vlk/descriptor_pool.hpp"
#include "ltb/vlk/device.hpp"
#include "ltb/vlk/instance.hpp"
#include "ltb/vlk/physical_device.hpp"
#include "ltb/vlk/surface.hpp"
#include "ltb/window/fwd.hpp"

namespace ltb::vlk::objs
{

struct VulkanGpuSettings
{
    InstanceSettings       instance        = { };
    DeviceSettings         device          = { };
    DescriptorPoolSettings descriptor_pool = { };
};

class VulkanGpu
{
public:
    /// \brief A GPU with no window or surface (compute and offscreen rendering only).
    static auto create( VulkanGpuSettings settings = { } ) -> utils::Result< VulkanGpu >;

    /// \brief A GPU capable of presenting to the given window, which has to stay where it
    ///        is for as long as this object exists. Use `window::GlfwWindow`,
    ///        `window::ExternalGlfwWindow` for a GLFW window created elsewhere, or any other
    ///        `window::Window` implementation.
    static auto create( window::Window const& window, VulkanGpuSettings settings = { } )
        -> utils::Result< VulkanGpu >;

    [[nodiscard( "Const getter" )]]
    auto instance( ) const -> Instance const&;
    auto instance( ) -> Instance&;

    /// \brief False if this GPU was created without a window.
    [[nodiscard( "Const getter" )]]
    auto has_surface( ) const -> bool;

    /// \brief The window's surface. Only valid if `has_surface()` is true.
    [[nodiscard( "Const getter" )]]
    auto surface( ) const -> Surface const&;
    auto surface( ) -> Surface&;

    [[nodiscard( "Const getter" )]]
    auto physical_device( ) const -> PhysicalDevice const&;

    [[nodiscard( "Const getter" )]]
    auto device( ) const -> Device const&;
    auto device( ) -> Device&;

    [[nodiscard( "Const getter" )]]
    auto descriptor_pool( ) const -> DescriptorPool const&;
    auto descriptor_pool( ) -> DescriptorPool&;

private:
    VulkanGpu(
        Instance                 instance,
        std::optional< Surface > surface,
        Device                   device,
        DescriptorPool           descriptor_pool
    );

    static auto create( window::Window const* window, VulkanGpuSettings settings )
        -> utils::Result< VulkanGpu >;

    // Declared in dependency order, so they are destroyed in reverse.
    Instance                 instance_;
    std::optional< Surface > surface_;
    Device                   device_;
    DescriptorPool           descriptor_pool_;
};

} // namespace ltb::vlk::objs
