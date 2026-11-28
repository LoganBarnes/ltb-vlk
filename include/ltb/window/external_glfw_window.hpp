// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/window/window.hpp"

struct GLFWwindow;

namespace ltb::window
{

/// \brief A GLFW window this library doesn't own.
/// \details GLFW must already be initialized, the window must have been created with
///          GLFW_CLIENT_API set to GLFW_NO_API, and it has to outlive this object.
class ExternalGlfwWindow : public Window
{
public:
    explicit ExternalGlfwWindow( GLFWwindow* window );

    /// \brief True if the window handle isn't null.
    [[nodiscard( "Const getter" )]]
    auto is_initialized( ) const -> bool override;

    [[nodiscard( "Const getter" )]]
    auto framebuffer_size( ) const -> glm::ivec2 override;

    [[nodiscard( "Const getter" )]]
    auto vulkan_instance_extensions( ) const
        -> utils::Result< std::vector< char const* > > override;

    [[nodiscard( "The caller owns the surface" )]]
    auto create_vulkan_surface( vk::Instance const& instance ) const
        -> utils::Result< vk::SurfaceKHR > override;

    /// \brief The raw GLFW window handle.
    [[nodiscard( "Const getter" )]]
    auto get( ) const -> GLFWwindow*;

private:
    GLFWwindow* window_ = nullptr;
};

} // namespace ltb::window
