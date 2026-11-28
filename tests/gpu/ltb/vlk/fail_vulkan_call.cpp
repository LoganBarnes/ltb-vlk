// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/fail_vulkan_call.hpp"

// external
#include <gtest/gtest.h>

// standard
#include <algorithm>
#include <optional>

namespace ltb::vlk
{
namespace
{

struct Fault
{
    std::string function       = { };
    VkResult    result         = VK_SUCCESS;
    uint32      calls_to_allow = 0U;
    uint32      times_failed   = 0U;
};

/// \brief The active fault, if any. Only one at a time.
auto active_fault( ) -> std::optional< Fault >&
{
    static auto fault = std::optional< Fault >{ };
    return fault;
}

/// \brief The result to return instead of calling `function`, if it should fail now.
auto injected_result( std::string_view const function ) -> std::optional< VkResult >
{
    auto& fault = active_fault( );
    if ( !fault.has_value( ) || ( fault->function != function ) )
    {
        return std::nullopt;
    }
    if ( fault->calls_to_allow > 0U )
    {
        --fault->calls_to_allow;
        return std::nullopt;
    }
    ++fault->times_failed;
    return fault->result;
}

/// \brief Returns the injected result, or forwards the call to the real device function.
///        `vkGetDeviceProcAddr` isn't replaced, so it finds the real one.
template < typename Function, typename... Args >
auto fail_or_forward( char const* const name, VkDevice const device, Args... args ) -> VkResult
{
    if ( auto const result = injected_result( name ) )
    {
        return result.value( );
    }
    auto const function = reinterpret_cast< Function >( ::vkGetDeviceProcAddr( device, name ) );
    return function( device, args... );
}

} // namespace

FailVulkanCall::FailVulkanCall(
    std::string_view const function,
    vk::Result const       result,
    uint32 const           calls_to_allow
)
{
    auto const& supported = supported_functions( );
    EXPECT_TRUE( std::ranges::find( supported, function ) != supported.end( ) )
        << function << " has no replacement in fail_vulkan_call.cpp, so it can't be made to fail";
    EXPECT_FALSE( active_fault( ).has_value( ) ) << "only one FailVulkanCall can exist at a time";

    active_fault( ) = Fault{
        .function       = std::string{ function },
        .result         = static_cast< VkResult >( result ),
        .calls_to_allow = calls_to_allow,
    };
}

FailVulkanCall::~FailVulkanCall( )
{
    active_fault( ).reset( );
}

auto FailVulkanCall::times_failed( ) const -> uint32
{
    return active_fault( ).has_value( ) ? active_fault( )->times_failed : 0U;
}

auto FailVulkanCall::supported_functions( ) -> std::vector< std::string > const&
{
    // Keep in sync with the replacements below.
    static auto const functions = std::vector< std::string >{
        "vkCreateBuffer",
        "vkAllocateMemory",
        "vkBindBufferMemory",
        "vkMapMemory",
    };
    return functions;
}

} // namespace ltb::vlk

// The replacements. Each has exactly the signature of the Vulkan function it replaces.
// NOLINTBEGIN(readability-identifier-naming)
extern "C"
{

    VKAPI_ATTR auto VKAPI_CALL vkCreateBuffer(
        VkDevice const                     device,
        VkBufferCreateInfo const* const    create_info,
        VkAllocationCallbacks const* const allocator,
        VkBuffer* const                    buffer
    ) -> VkResult
    {
        return ltb::vlk::fail_or_forward<
            PFN_vkCreateBuffer >( "vkCreateBuffer", device, create_info, allocator, buffer );
    }

    VKAPI_ATTR auto VKAPI_CALL vkAllocateMemory(
        VkDevice const                     device,
        VkMemoryAllocateInfo const* const  allocate_info,
        VkAllocationCallbacks const* const allocator,
        VkDeviceMemory* const              memory
    ) -> VkResult
    {
        return ltb::vlk::fail_or_forward<
            PFN_vkAllocateMemory >( "vkAllocateMemory", device, allocate_info, allocator, memory );
    }

    VKAPI_ATTR auto VKAPI_CALL vkBindBufferMemory(
        VkDevice const       device,
        VkBuffer const       buffer,
        VkDeviceMemory const memory,
        VkDeviceSize const   memory_offset
    ) -> VkResult
    {
        return ltb::vlk::fail_or_forward<
            PFN_vkBindBufferMemory >( "vkBindBufferMemory", device, buffer, memory, memory_offset );
    }

    VKAPI_ATTR auto VKAPI_CALL vkMapMemory(
        VkDevice const         device,
        VkDeviceMemory const   memory,
        VkDeviceSize const     offset,
        VkDeviceSize const     size,
        VkMemoryMapFlags const flags,
        void** const           data
    ) -> VkResult
    {
        return ltb::vlk::fail_or_forward<
            PFN_vkMapMemory >( "vkMapMemory", device, memory, offset, size, flags, data );
    }

} // extern "C"
// NOLINTEND(readability-identifier-naming)
