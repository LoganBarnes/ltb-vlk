// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/utils/result.hpp"
#include "ltb/vlk/vulkan.hpp"

// external
#include <glm/glm.hpp>

// standard
#include <vector>

namespace ltb::window
{

/// \brief Everything the Vulkan objects need from a window to present to it.
/// \details Implement this to use a window from any framework (SDL, Qt, a native
///          handle, ...). `GlfwWindow` and `ExternalGlfwWindow` are the GLFW versions.
///          A window has to outlive the objects it is passed to, and must not be moved
///          while they exist (they keep a pointer to it).
class Window
{
public:
    virtual ~Window( ) = default;

    /// \brief The current size of the window's framebuffer in pixels.
    [[nodiscard( "Const getter" )]]
    virtual auto framebuffer_size( ) const -> glm::ivec2 = 0;

    /// \brief The vk::Instance extensions needed to create a surface for this window.
    ///        The strings have to stay valid until the instance is created.
    [[nodiscard( "Const getter" )]]
    virtual auto vulkan_instance_extensions( ) const
        -> utils::Result< std::vector< char const* > > = 0;

    /// \brief Creates a surface that presents to this window. The caller owns the
    ///        surface and destroys it before the instance.
    [[nodiscard( "The caller owns the surface" )]]
    virtual auto create_vulkan_surface( vk::Instance const& instance ) const
        -> utils::Result< vk::SurfaceKHR > = 0;
};

} // namespace ltb::window
