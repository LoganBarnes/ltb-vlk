// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/utils/types.hpp"
#include "ltb/vlk/vulkan.hpp"

// standard
#include <string>
#include <string_view>
#include <vector>

namespace ltb::vlk
{

/// \brief Makes one Vulkan call fail for as long as this object exists, so the code that
///        handles the failure can be tested with a real device.
///
/// \code{.cpp}
/// auto const fault = FailVulkanCall{ "vkAllocateMemory" };
/// EXPECT_FALSE( objs::VulkanBuffer::create( gpu( ), settings ).has_value( ) );
/// EXPECT_EQ( fault.times_failed( ), 1U );
/// \endcode
///
/// How it works: fail_vulkan_call.cpp defines functions with the same names as the Vulkan
/// functions in `supported_functions()`. The test executable links the library statically,
/// so the library's calls reach those definitions instead of the Vulkan loader's. They
/// either return the injected result or forward the call to the real function.
///
/// Limits: only the functions in `supported_functions()` can fail (the constructor
/// asserts on any other name), only one fault can be active at a time, and it isn't
/// thread safe.
class FailVulkanCall
{
public:
    /// \brief Fails every call to `function` with `result`, after letting the first
    ///        `calls_to_allow` calls through.
    explicit FailVulkanCall(
        std::string_view function,
        vk::Result       result         = vk::Result::eErrorOutOfDeviceMemory,
        uint32           calls_to_allow = 0U
    );
    ~FailVulkanCall( );

    FailVulkanCall( FailVulkanCall const& )                    = delete;
    auto operator=( FailVulkanCall const& ) -> FailVulkanCall& = delete;
    FailVulkanCall( FailVulkanCall&& )                         = delete;
    auto operator=( FailVulkanCall&& ) -> FailVulkanCall&      = delete;

    /// \brief How many calls have been made to fail so far.
    [[nodiscard( "Const getter" )]]
    auto times_failed( ) const -> uint32;

    /// \brief The Vulkan functions that can be made to fail.
    [[nodiscard( "Const getter" )]]
    static auto supported_functions( ) -> std::vector< std::string > const&;
};

} // namespace ltb::vlk
