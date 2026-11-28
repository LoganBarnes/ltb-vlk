// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/vlk/headless_gpu_fixture.hpp"
#include "ltb/window/window.hpp"

// standard
#include <algorithm>
#include <string_view>

namespace ltb::vlk
{

inline constexpr auto headless_size = glm::ivec2{ 640, 480 };

/// \brief A window from "another framework": it has no operating system window and
///        presents to a VK_EXT_headless_surface, so it works without a display.
class HeadlessSurfaceWindow : public window::Window
{
public:
    [[nodiscard( "Const getter" )]]
    auto framebuffer_size( ) const -> glm::ivec2 override
    {
        return size;
    }

    [[nodiscard( "Const getter" )]]
    auto vulkan_instance_extensions( ) const -> utils::Result< std::vector< char const* > > override
    {
        return std::vector< char const* >{
            VK_KHR_SURFACE_EXTENSION_NAME,
            VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME,
        };
    }

    [[nodiscard( "The caller owns the surface" )]]
    auto create_vulkan_surface( vk::Instance const& instance ) const
        -> utils::Result< vk::SurfaceKHR > override
    {
        if ( fail_surface_creation )
        {
            return LTB_MAKE_UNEXPECTED_ERROR( "This window has no surface" );
        }
        auto const created
            = instance.createHeadlessSurfaceEXT( vk::HeadlessSurfaceCreateInfoEXT{ } );
        if ( vk::Result::eSuccess != created.result )
        {
            return LTB_MAKE_UNEXPECTED_ERROR(
                "createHeadlessSurfaceEXT() failed: {}",
                vk::to_string( created.result )
            );
        }
        return created.value;
    }

    glm::ivec2 size                  = headless_size;
    bool       fail_surface_creation = false;
};

inline auto headless_surfaces_are_supported( ) -> bool
{
    auto const extensions = vk::enumerateInstanceExtensionProperties( );
    if ( vk::Result::eSuccess != extensions.result )
    {
        return false;
    }
    return std::ranges::any_of( extensions.value, []( vk::ExtensionProperties const& extension ) {
        return std::string_view{ extension.extensionName }
            == VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME;
    } );
}

// Uses the fixture's windowless GPU only to skip these tests when there is no Vulkan device.
class WindowSurfaceTest : public HeadlessGpuTest
{
protected:
    void SetUp( ) override
    {
        HeadlessGpuTest::SetUp( );
        if ( IsSkipped( ) || HasFatalFailure( ) )
        {
            return;
        }
        if ( !headless_surfaces_are_supported( ) )
        {
            GTEST_SKIP( ) << VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME << " isn't supported";
        }
    }
};

} // namespace ltb::vlk
