// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/utils/result.hpp"
#include "ltb/vlk/fwd.hpp"
#include "ltb/vlk/vulkan.hpp"
#include "ltb/window/fwd.hpp"

namespace ltb::vlk
{

/// \brief A surface that presents to a window. The window has to stay where it is (not be
///        moved or destroyed) for as long as the surface exists.
class Surface
{
public:
    static auto create( Instance const& instance, window::Window const& window )
        -> utils::Result< Surface >;

    [[nodiscard( "Const getter" )]]
    auto get( ) const -> vk::SurfaceKHR const&;
    auto get( ) -> vk::SurfaceKHR&;

    /// \brief The current size of the window's framebuffer.
    [[nodiscard( "Const getter" )]]
    auto framebuffer_size( ) const -> vk::Extent2D;

private:
    Surface( window::Window const& window, vk::UniqueSurfaceKHR surface );

    window::Window const* window_;
    vk::UniqueSurfaceKHR  surface_;
};

} // namespace ltb::vlk
