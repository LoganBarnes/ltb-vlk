// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/vlk/command_buffer.hpp"
#include "ltb/vlk/command_pool.hpp"
#include "ltb/vlk/fence.hpp"
#include "ltb/vlk/fwd.hpp"
#include "ltb/vlk/objs/frame_info.hpp"
#include "ltb/vlk/objs/vulkan_gpu.hpp"
#include "ltb/vlk/semaphore.hpp"

namespace ltb::vlk::objs
{

struct VulkanCommandAndSyncSettings
{
    uint32 frame_count = 0U;
    uint32 image_count = 0U;

    CommandPoolSettings command_pool = { };
};

enum class ResetCommandBuffer
{
    No,
    Yes,
};

struct FrameObjects
{
    vk::CommandBuffer command_buffer;
    vk::Fence         frame_fence;
    vk::Semaphore     frame_semaphore;
};

struct SemaphoreAndStage
{
    vk::Semaphore          semaphore = nullptr;
    vk::PipelineStageFlags stage     = vk::PipelineStageFlagBits::eNone;
};

/// \brief The frame slot before `index`, wrapping around. Returns 0 if `frame_count` is 0.
constexpr auto previous_frame_index( uint32 const index, uint32 const frame_count ) -> uint32
{
    return ( 0U == frame_count ) ? 0U
                                 : ( ( index % frame_count ) + frame_count - 1U ) % frame_count;
}

/// \brief The frame slot after `index`, wrapping around. Returns 0 if `frame_count` is 0.
constexpr auto next_frame_index( uint32 const index, uint32 const frame_count ) -> uint32
{
    return ( 0U == frame_count ) ? 0U : ( ( index % frame_count ) + 1U ) % frame_count;
}

enum class SwapchainStatus
{
    UpToDate,
    NeedsRebuild,
};

class VulkanCommandAndSync
{
public:
    static auto create( VulkanGpu const& gpu, VulkanCommandAndSyncSettings settings )
        -> utils::Result< VulkanCommandAndSync >;

    /// \brief Waits for this frame slot's previous work, then acquires the next swapchain image.
    ///
    /// Returns `std::nullopt` if the swapchain is out of date; rebuild it (e.g.
    /// `VulkanPresentation::rebuild( gpu, { .rebuild = Rebuild::Always } )`) and try again next
    /// frame.
    ///
    /// If a frame is returned, its `image_semaphore` will be signaled, so the frame must be
    /// submitted with `end_frame`. An error between `start_frame` and `end_frame` leaves the
    /// semaphore signaled and the frame slot unusable, so treat it as fatal.
    auto start_frame( Swapchain const& swapchain ) -> utils::Result< std::optional< FrameInfo > >;
    auto start_frame( Swapchain const& swapchain, ResetCommandBuffer reset_command_buffer )
        -> utils::Result< std::optional< FrameInfo > >;

    auto start_frame( ) -> utils::Result< std::optional< FrameInfo > >;
    auto start_frame( ResetCommandBuffer reset_command_buffer )
        -> utils::Result< std::optional< FrameInfo > >;

    auto get_frame_objects( ) -> FrameObjects;
    auto get_frame_objects( uint32 frame_index ) -> utils::Result< FrameObjects >;
    auto get_present_semaphore( FrameInfo const& frame ) -> utils::Result< vk::Semaphore >;

    auto end_frame( FrameInfo const& frame, vk::Queue const& submit_queue )
        -> utils::Result< void >;

    auto end_frame(
        FrameInfo const&                        frame,
        std::vector< SemaphoreAndStage > const& wait_until_signaled,
        std::vector< vk::Semaphore > const&     signal_when_finished,
        vk::Queue const&                        submit_queue
    ) -> utils::Result< void >;

    /// \brief Presents the frame's swapchain image. `NeedsRebuild` means the swapchain no
    ///        longer matches the surface (out of date or suboptimal) and should be rebuilt.
    auto present_frame(
        FrameInfo const& frame,
        Swapchain const& swapchain,
        vk::Queue const& present_queue
    ) -> utils::Result< SwapchainStatus >;

    auto increment_frame( ) -> void;

    [[nodiscard( "Const getter" )]] auto frame_index( ) const -> uint32;
    [[nodiscard( "Const getter" )]] auto previous_frame( ) const -> uint32;
    [[nodiscard( "Const getter" )]] auto compute_previous_frame( uint32 index ) const -> uint32;
    [[nodiscard( "Const getter" )]] auto compute_next_frame( uint32 index ) const -> uint32;

    [[nodiscard( "Const getter" )]]
    auto command_pool( ) const -> CommandPool const&;
    auto command_pool( ) -> CommandPool&;

    [[nodiscard( "Const getter" )]]
    auto command_buffers( ) const -> std::vector< CommandBuffer > const&;
    auto command_buffers( ) -> std::vector< CommandBuffer >&;

    [[nodiscard( "Const getter" )]]
    auto frame_fences( ) const -> std::vector< Fence > const&;
    auto frame_fences( ) -> std::vector< Fence >&;

    [[nodiscard( "Const getter" )]]
    auto frame_semaphores( ) const -> std::vector< Semaphore > const&;
    auto frame_semaphores( ) -> std::vector< Semaphore >&;

    [[nodiscard( "Const getter" )]]
    auto image_semaphores( ) const -> std::vector< Semaphore > const&;
    auto image_semaphores( ) -> std::vector< Semaphore >&;

private:
    VulkanCommandAndSync(
        vk::Device                   device,
        CommandPool                  command_pool,
        std::vector< CommandBuffer > command_buffers,
        std::vector< Fence >         frame_fences,
        std::vector< Semaphore >     frame_semaphores,
        std::vector< Semaphore >     image_semaphores
    );

    /// \brief The device everything here was created from (not owned).
    vk::Device device_;

    // The command buffers are destroyed before their pool (member order).
    CommandPool                  command_pool_;
    std::vector< CommandBuffer > command_buffers_;
    std::vector< Fence >         frame_fences_;
    std::vector< Semaphore >     frame_semaphores_;

    uint32 frame_index_ = 0U;

    std::vector< Semaphore > image_semaphores_;
};

} // namespace ltb::vlk::objs
