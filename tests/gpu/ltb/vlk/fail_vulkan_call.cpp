// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/fail_vulkan_call.hpp"

// external
#include <gtest/gtest.h>

// system
#if !defined( _WIN32 )
#include <dlfcn.h>
#endif

// standard
#include <algorithm>
#include <optional>
#include <unordered_map>

namespace ltb::vlk
{
namespace
{

struct Fault
{
    std::string function       = { };
    VkResult    result         = VK_SUCCESS;
    uint32      calls_to_allow = 0U;
    uint32      calls_to_fail  = 0U;
    bool        call_anyway    = false;
    uint32      times_failed   = 0U;
};

struct Injection
{
    VkResult result      = VK_SUCCESS;
    bool     call_anyway = false;
};

/// \brief The active fault, if any. Only one at a time.
auto active_fault( ) -> std::optional< Fault >&
{
    static auto fault = std::optional< Fault >{ };
    return fault;
}

/// \brief The device each queue came from (see the `vkGetDeviceQueue` replacement).
auto queue_devices( ) -> std::unordered_map< VkQueue, VkDevice >&
{
    static auto devices = std::unordered_map< VkQueue, VkDevice >{ };
    return devices;
}

/// \brief What to do instead of only calling `function`, if it should fail now.
auto injection( std::string_view const function ) -> std::optional< Injection >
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
    if ( fault->times_failed >= fault->calls_to_fail )
    {
        return std::nullopt;
    }
    ++fault->times_failed;
    return Injection{ .result = fault->result, .call_anyway = fault->call_anyway };
}

/// \brief Returns the injected result, or calls the real function, which is found through
///        `device`. `vkGetDeviceProcAddr` isn't replaced, so it finds the real one.
template < typename Function, typename... Args >
auto fail_or_call( char const* const name, VkDevice const device, Args... args ) -> VkResult
{
    auto const injected = injection( name );
    if ( injected.has_value( ) && !injected->call_anyway )
    {
        return injected->result;
    }
    auto const function = reinterpret_cast< Function >( ::vkGetDeviceProcAddr( device, name ) );
    auto const result   = function( args... );
    return injected.has_value( ) ? injected->result : result;
}

/// \brief For functions whose first parameter is the device.
template < typename Function, typename... Args >
auto fail_or_forward( char const* const name, VkDevice const device, Args... args ) -> VkResult
{
    return fail_or_call< Function >( name, device, device, args... );
}

/// \brief For functions whose first parameter is a queue.
template < typename Function, typename... Args >
auto fail_or_forward( char const* const name, VkQueue const queue, Args... args ) -> VkResult
{
    auto const& devices = queue_devices( );
    auto const  device  = devices.find( queue );
    if ( device == devices.end( ) )
    {
        ADD_FAILURE( ) << name << " was called with a queue that vkGetDeviceQueue didn't return";
        return VK_ERROR_UNKNOWN;
    }
    return fail_or_call< Function >( name, device->second, queue, args... );
}

} // namespace

FailVulkanCall::FailVulkanCall(
    std::string_view const       function,
    FailVulkanCallSettings const settings
)
{
    auto const& supported = supported_functions( );
    EXPECT_TRUE( std::ranges::find( supported, function ) != supported.end( ) )
        << function << " has no replacement in fail_vulkan_call.cpp, so it can't be made to fail";
    EXPECT_FALSE( active_fault( ).has_value( ) ) << "only one FailVulkanCall can exist at a time";

    active_fault( ) = Fault{
        .function       = std::string{ function },
        .result         = static_cast< VkResult >( settings.result ),
        .calls_to_allow = settings.calls_to_allow,
        .calls_to_fail  = settings.calls_to_fail,
        .call_anyway    = settings.call_real_function,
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
        "vkAcquireNextImageKHR",
        "vkQueueSubmit",
        "vkQueuePresentKHR",
        "vkCreateShaderModule",
        "vkCreateDescriptorSetLayout",
        "vkAllocateDescriptorSets",
        "vkCreatePipelineLayout",
        "vkCreateGraphicsPipelines",
        "vkCreateComputePipelines",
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

    VKAPI_ATTR auto VKAPI_CALL vkAcquireNextImageKHR(
        VkDevice const       device,
        VkSwapchainKHR const swapchain,
        uint64_t const       timeout,
        VkSemaphore const    semaphore,
        VkFence const        fence,
        uint32_t* const      image_index
    ) -> VkResult
    {
        return ltb::vlk::fail_or_forward< PFN_vkAcquireNextImageKHR >(
            "vkAcquireNextImageKHR",
            device,
            swapchain,
            timeout,
            semaphore,
            fence,
            image_index
        );
    }

    VKAPI_ATTR auto VKAPI_CALL vkQueueSubmit(
        VkQueue const             queue,
        uint32_t const            submit_count,
        VkSubmitInfo const* const submits,
        VkFence const             fence
    ) -> VkResult
    {
        return ltb::vlk::fail_or_forward<
            PFN_vkQueueSubmit >( "vkQueueSubmit", queue, submit_count, submits, fence );
    }

    VKAPI_ATTR auto VKAPI_CALL
    vkQueuePresentKHR( VkQueue const queue, VkPresentInfoKHR const* const present_info ) -> VkResult
    {
        return ltb::vlk::fail_or_forward<
            PFN_vkQueuePresentKHR >( "vkQueuePresentKHR", queue, present_info );
    }

    VKAPI_ATTR auto VKAPI_CALL vkCreateShaderModule(
        VkDevice const                        device,
        VkShaderModuleCreateInfo const* const create_info,
        VkAllocationCallbacks const* const    allocator,
        VkShaderModule* const                 shader_module
    ) -> VkResult
    {
        return ltb::vlk::fail_or_forward< PFN_vkCreateShaderModule >(
            "vkCreateShaderModule",
            device,
            create_info,
            allocator,
            shader_module
        );
    }

    VKAPI_ATTR auto VKAPI_CALL vkCreateDescriptorSetLayout(
        VkDevice const                               device,
        VkDescriptorSetLayoutCreateInfo const* const create_info,
        VkAllocationCallbacks const* const           allocator,
        VkDescriptorSetLayout* const                 set_layout
    ) -> VkResult
    {
        return ltb::vlk::fail_or_forward< PFN_vkCreateDescriptorSetLayout >(
            "vkCreateDescriptorSetLayout",
            device,
            create_info,
            allocator,
            set_layout
        );
    }

    VKAPI_ATTR auto VKAPI_CALL vkAllocateDescriptorSets(
        VkDevice const                           device,
        VkDescriptorSetAllocateInfo const* const allocate_info,
        VkDescriptorSet* const                   descriptor_sets
    ) -> VkResult
    {
        return ltb::vlk::fail_or_forward< PFN_vkAllocateDescriptorSets >(
            "vkAllocateDescriptorSets",
            device,
            allocate_info,
            descriptor_sets
        );
    }

    VKAPI_ATTR auto VKAPI_CALL vkCreatePipelineLayout(
        VkDevice const                          device,
        VkPipelineLayoutCreateInfo const* const create_info,
        VkAllocationCallbacks const* const      allocator,
        VkPipelineLayout* const                 pipeline_layout
    ) -> VkResult
    {
        return ltb::vlk::fail_or_forward< PFN_vkCreatePipelineLayout >(
            "vkCreatePipelineLayout",
            device,
            create_info,
            allocator,
            pipeline_layout
        );
    }

    VKAPI_ATTR auto VKAPI_CALL vkCreateGraphicsPipelines(
        VkDevice const                            device,
        VkPipelineCache const                     pipeline_cache,
        uint32_t const                            create_info_count,
        VkGraphicsPipelineCreateInfo const* const create_infos,
        VkAllocationCallbacks const* const        allocator,
        VkPipeline* const                         pipelines
    ) -> VkResult
    {
        return ltb::vlk::fail_or_forward< PFN_vkCreateGraphicsPipelines >(
            "vkCreateGraphicsPipelines",
            device,
            pipeline_cache,
            create_info_count,
            create_infos,
            allocator,
            pipelines
        );
    }

    VKAPI_ATTR auto VKAPI_CALL vkCreateComputePipelines(
        VkDevice const                           device,
        VkPipelineCache const                    pipeline_cache,
        uint32_t const                           create_info_count,
        VkComputePipelineCreateInfo const* const create_infos,
        VkAllocationCallbacks const* const       allocator,
        VkPipeline* const                        pipelines
    ) -> VkResult
    {
        return ltb::vlk::fail_or_forward< PFN_vkCreateComputePipelines >(
            "vkCreateComputePipelines",
            device,
            pipeline_cache,
            create_info_count,
            create_infos,
            allocator,
            pipelines
        );
    }

    // Never fails. It only remembers each queue's device, so the queue functions above can
    // find the real functions.
    //
    // The real function is the next definition after this one (the loader's), not the one
    // `vkGetDeviceProcAddr` returns: the loader returns its own `vkGetDeviceQueue` for it, and
    // a loader that looks that address up by name (the SDK's does) finds this replacement
    // instead, so calling it recursed forever. A Windows DLL's references to its own functions
    // can't be replaced, so there `vkGetDeviceProcAddr` does return the loader's function.
    VKAPI_ATTR auto VKAPI_CALL vkGetDeviceQueue(
        VkDevice const device,
        uint32_t const queue_family_index,
        uint32_t const queue_index,
        VkQueue* const queue
    ) -> void
    {
#if defined( _WIN32 )
        auto const function = reinterpret_cast< PFN_vkGetDeviceQueue >(
            ::vkGetDeviceProcAddr( device, "vkGetDeviceQueue" )
        );
#else
        static auto const function = reinterpret_cast< PFN_vkGetDeviceQueue >(
            ::dlsym( RTLD_NEXT, "vkGetDeviceQueue" )
        );
#endif
        if ( nullptr == function )
        {
            ADD_FAILURE( ) << "the loader's vkGetDeviceQueue wasn't found";
            *queue = VK_NULL_HANDLE;
            return;
        }
        function( device, queue_family_index, queue_index, queue );
        ltb::vlk::queue_devices( )[ *queue ] = device;
    }

} // extern "C"
// NOLINTEND(readability-identifier-naming)
