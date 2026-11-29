// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/command_buffer.hpp"
#include "ltb/vlk/command_pool.hpp"
#include "ltb/vlk/device.hpp"
#include "ltb/vlk/objs/vulkan_buffer.hpp"
#include "ltb/vlk/objs/vulkan_gpu.hpp"

// standard
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

namespace ltb::vlk
{

/// \brief A shader from `tests/gpu/shaders`, compiled to SPIR-V by the test build.
inline auto test_spirv_file( std::string_view const shader_name ) -> std::filesystem::path
{
    return std::filesystem::path{ LTB_VLK_TEST_SPIRV_DIR }
         / ( std::string{ shader_name } + ".spv" );
}

/// \brief Records commands into a new command buffer with `record`, submits them to the
///        graphics queue and waits for them to finish.
template < typename Record >
auto run_commands( objs::VulkanGpu const& gpu, Record&& record ) -> utils::Result< void >
{
    auto const& device = gpu.device( );
    LTB_CHECK( auto const command_pool, CommandPool::create( device ) );
    LTB_CHECK( auto const command_buffer, CommandBuffer::create( device, command_pool ) );
    auto const& commands = command_buffer.get( );

    VK_CHECK( commands.begin(
        vk::CommandBufferBeginInfo{ }.setFlags( vk::CommandBufferUsageFlagBits::eOneTimeSubmit )
    ) );
    LTB_CHECK( std::invoke( std::forward< Record >( record ), commands ) );
    VK_CHECK( commands.end( ) );

    auto const queue = device.queues( ).at( QueueType::Graphics );
    VK_CHECK( queue.submit( vk::SubmitInfo{ }.setCommandBuffers( commands ), nullptr ) );
    VK_CHECK( queue.waitIdle( ) );

    return utils::success( );
}

/// \brief Records a barrier that makes what `stage` wrote visible to the host, so a mapped
///        buffer can be read once the commands have finished.
inline auto record_host_read_barrier(
    vk::CommandBuffer const&     commands,
    vk::PipelineStageFlags const stage,
    vk::AccessFlags const        access
) -> void
{
    auto const barrier = vk::MemoryBarrier{ }.setSrcAccessMask( access ).setDstAccessMask(
        vk::AccessFlagBits::eHostRead
    );
    commands.pipelineBarrier( stage, vk::PipelineStageFlagBits::eHost, { }, barrier, { }, { } );
}

/// \brief A buffer the host can write and read through `mapped_data()`.
inline auto create_mapped_buffer(
    objs::VulkanGpu const&     gpu,
    vk::DeviceSize const       size,
    vk::BufferUsageFlags const usage
) -> utils::Result< objs::VulkanBuffer >
{
    return objs::VulkanBuffer::create(
        gpu,
        {
            .layout       = { .total_size = size },
            .buffer_usage = usage,
            .memory_properties
            = vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent,
            .store_mapped_value = true,
        }
    );
}

/// \brief Points `binding` of `set` at the whole of `buffer`.
inline auto write_buffer_descriptor(
    objs::VulkanGpu const&    gpu,
    vk::DescriptorSet const   set,
    uint32 const              binding,
    vk::DescriptorType const  type,
    objs::VulkanBuffer const& buffer
) -> void
{
    auto const buffer_info = vk::DescriptorBufferInfo{ }
                                 .setBuffer( buffer.buffer( ).get( ) )
                                 .setOffset( 0U )
                                 .setRange( buffer.layout( ).total_size );
    auto const write       = vk::WriteDescriptorSet{ }
                                 .setDstSet( set )
                                 .setDstBinding( binding )
                                 .setDescriptorType( type )
                                 .setBufferInfo( buffer_info );
    gpu.device( ).get( ).updateDescriptorSets( write, { } );
}

} // namespace ltb::vlk
