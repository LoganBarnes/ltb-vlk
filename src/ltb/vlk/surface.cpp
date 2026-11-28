// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/surface.hpp"

// project
#include "ltb/utils/types.hpp"
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/instance.hpp"
#include "ltb/window/window.hpp"

// external
#include <spdlog/spdlog.h>

namespace ltb::vlk
{

Surface::Surface( window::Window const& window, vk::UniqueSurfaceKHR surface )
    : window_( &window )
    , surface_( std::move( surface ) )
{
}

auto Surface::create( Instance const& instance, window::Window const& window )
    -> utils::Result< Surface >
{
    LTB_CHECK( auto const surface, window.create_vulkan_surface( instance.get( ) ) );

    return Surface{ window, vk::UniqueSurfaceKHR{ surface, instance.get( ) } };
}

auto Surface::get( ) const -> vk::SurfaceKHR const&
{
    return surface_.get( );
}

auto Surface::get( ) -> vk::SurfaceKHR&
{
    return surface_.get( );
}

auto Surface::framebuffer_size( ) const -> vk::Extent2D
{
    // A minimized window can report a size of zero, but never a negative one.
    auto const size = glm::max( window_->framebuffer_size( ), glm::ivec2{ 0, 0 } );

    return {
        static_cast< uint32 >( size.x ),
        static_cast< uint32 >( size.y ),
    };
}

} // namespace ltb::vlk
