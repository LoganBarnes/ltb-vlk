// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/window/glfw_utils.hpp"

namespace ltb::window
{

/// \brief A context for the GLFW library.
class GlfwContext
{
public:
    /// \brief Initializes the GLFW library. It is terminated when the context is destroyed.
    static auto create( ) -> utils::Result< GlfwContext >;

    /// \brief Polls for input events and returns immediately.
    auto poll_events( ) const -> void;

    /// \brief Blocks until input events are received.
    auto wait_for_events( ) const -> void;

private:
    explicit GlfwContext( GlfwHandle glfw );

    /// \brief RAII object to handle a GLFW context.
    GlfwHandle glfw_;
};

} // namespace ltb::window
