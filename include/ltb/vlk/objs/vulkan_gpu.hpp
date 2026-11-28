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
    VulkanGpu( );

    /// \brief A GPU capable of presenting to the given window, which has to outlive this
    ///        object. Use `window::GlfwWindow`, `window::ExternalGlfwWindow` for a GLFW
    ///        window created elsewhere, or any other `window::Window` implementation.
    explicit( false ) VulkanGpu( window::Window const& window );

    auto initialize( VulkanGpuSettings settings ) -> utils::Result< void >;

    [[nodiscard( "Const getter" )]]
    auto is_initialized( ) const -> bool;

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
    auto physical_device( ) -> PhysicalDevice&;

    [[nodiscard( "Const getter" )]]
    auto device( ) const -> Device const&;
    auto device( ) -> Device&;

    [[nodiscard( "Const getter" )]]
    auto descriptor_pool( ) const -> DescriptorPool const&;
    auto descriptor_pool( ) -> DescriptorPool&;

private:
    /// \brief Null if this GPU was created without a window.
    window::Window const* window_ = nullptr;

    Instance                 instance_        = { };
    std::optional< Surface > surface_         = std::nullopt;
    PhysicalDevice           physical_device_ = { instance_ };
    Device                   device_          = { physical_device_ };

    DescriptorPool descriptor_pool_ = { device_ };

    bool initialized_ = false;
};

} // namespace ltb::vlk::objs
