// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/utils/types.hpp"
#include "ltb/vlk/vulkan.hpp"

// standard
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace ltb::vlk
{

struct FailVulkanCallSettings
{
    /// \brief What the failing calls return.
    vk::Result result = vk::Result::eErrorOutOfDeviceMemory;

    /// \brief How many calls go through before the first one fails.
    uint32 calls_to_allow = 0U;

    /// \brief How many calls fail before calls go through again. Fewer than "all" makes
    ///        a failure that goes away by itself.
    uint32 calls_to_fail = std::numeric_limits< uint32 >::max( );

    /// \brief Calls the real function anyway, then returns `result` instead of what it
    ///        returned. For results that are reported after the work was done, such as a
    ///        present that reports `eErrorOutOfDateKHR` or `eSuboptimalKHR`.
    bool call_real_function = false;
};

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
/// Functions that take a `VkQueue` find the real function through the queue's device.
/// `vkGetDeviceQueue` is replaced too, to remember which device each queue came from.
///
/// Limits: only the functions in `supported_functions()` can fail (the constructor
/// asserts on any other name), only one fault per function can be active at a time, and
/// it isn't thread safe.
class FailVulkanCall
{
public:
    /// \brief Fails calls to `function` as `settings` says (by default, every call).
    explicit FailVulkanCall( std::string_view function, FailVulkanCallSettings settings = { } );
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

private:
    /// \brief The function this object makes fail. Empty if another one already did.
    std::string function_ = { };
};

} // namespace ltb::vlk
