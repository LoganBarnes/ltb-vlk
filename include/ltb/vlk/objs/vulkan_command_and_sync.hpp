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

// standard
#include <concepts>
#include <functional>
#include <optional>
#include <vector>

namespace ltb::vlk::objs
{

struct VulkanCommandAndSyncSettings
{
    uint32 frame_count = 0U;
    uint32 image_count = 0U;

    CommandPoolSettings command_pool = { };
};

/// \brief How a frame's command buffer gets its commands.
enum class FrameCommands
{
    /// \brief The command buffer is reset and recorded again every frame. The frame
    ///        functions begin and end the recording around the callback.
    RecordEachFrame,

    /// \brief The command buffers were recorded once, up front (see
    ///        `get_frame_objects( frame_index )`), and are submitted as they are.
    RecordedOnce,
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

/// \brief Settings for `VulkanCommandAndSync::submit_frame`.
struct SubmitFrameSettings
{
    vk::Queue     submit_queue = nullptr;
    FrameCommands commands     = FrameCommands::RecordEachFrame;

    /// \brief Work that has to finish before this frame's commands run, e.g. the semaphore
    ///        an earlier `submit_frame` returned.
    std::vector< SemaphoreAndStage > wait_until_signaled = { };
};

/// \brief Settings for `VulkanCommandAndSync::render_frame`.
struct RenderFrameSettings
{
    vk::Queue     submit_queue  = nullptr;
    vk::Queue     present_queue = nullptr;
    FrameCommands commands      = FrameCommands::RecordEachFrame;

    /// \brief Work that has to finish before this frame's commands run, e.g. the semaphore
    ///        `submit_frame` returned for a compute pass. The swapchain image is always
    ///        waited for.
    std::vector< SemaphoreAndStage > wait_until_signaled = { };
};

/// \brief A function the frame functions call to record a frame's commands (or to update
///        anything else the frame needs, such as uniforms). An error it returns ends the
///        frame without submitting anything.
template < typename Function >
concept RecordsFrame = requires( Function&& function, FrameInfo const& frame ) {
    {
        std::invoke( std::forward< Function >( function ), frame )
    } -> std::same_as< utils::Result< void > >;
};

/// \brief A command buffer, fence and semaphore for each frame in flight, and the steps
///        that turn recorded commands into a finished frame.
class VulkanCommandAndSync
{
public:
    static auto create( VulkanGpu const& gpu, VulkanCommandAndSyncSettings settings )
        -> utils::Result< VulkanCommandAndSync >;

    /// \brief Runs one frame that is presented to `swapchain`.
    ///
    /// Waits for this frame slot's previous work, acquires a swapchain image, calls
    /// `record` to record the commands, submits them, presents the image and moves on to
    /// the next frame slot. `record` is called with the frame's command buffer already
    /// recording (unless the commands were recorded once, up front).
    ///
    /// Returns `NeedsRebuild` if the swapchain no longer matches the surface: rebuild it
    /// (e.g. `VulkanPresentation::rebuild( gpu, { .rebuild = Rebuild::Always } )`) before
    /// the next frame. If the image couldn't be acquired, `record` isn't called.
    ///
    /// Recovering from an error: if acquiring the image fails, the error is returned and
    /// the next call simply tries again. If `record` (or a later step) fails, the error is
    /// returned and the frame is abandoned. Its swapchain image was acquired but can't be
    /// presented, so the swapchain has to be rebuilt before it is used again. Until it
    /// is, calls with the same swapchain return `NeedsRebuild` without doing anything.
    /// After the rebuild, frames run normally again, in the same frame slot. If the
    /// cleanup after a failure fails as well (e.g. the queue keeps refusing work), the
    /// next call finishes it first, and returns the error if it fails again.
    ///
    /// A lost device can't be recovered from here. Its error has the kind
    /// `utils::Error::Kind::DeviceLost`. Nothing created from the device works again, so
    /// stop rendering (usually by exiting, so the app is restarted). See
    /// `tests/gpu/ltb/vlk/recovery_demo_tests.cpp`.
    template < RecordsFrame Record >
    auto
    render_frame( Swapchain const& swapchain, RenderFrameSettings const& settings, Record&& record )
        -> utils::Result< SwapchainStatus >
    {
        // Checked before an image is acquired, so a mistake here doesn't cost a rebuild.
        LTB_CHECK_VALID(
            settings.submit_queue,
            "RenderFrameSettings::submit_queue has to be set (e.g. the device's graphics queue)"
        );
        LTB_CHECK_VALID(
            settings.present_queue,
            "RenderFrameSettings::present_queue has to be set (the device's surface queue)"
        );

        LTB_CHECK(
            auto const maybe_frame,
            this->start_frame( swapchain, settings.commands, settings.submit_queue )
        );
        if ( !maybe_frame.has_value( ) )
        {
            return SwapchainStatus::NeedsRebuild;
        }
        auto const& frame = maybe_frame.value( );

        // From here on the swapchain image is acquired, so a failure has to abandon the
        // frame instead of only returning.
        if ( auto recorded
             = this->record_commands( frame, settings.commands, std::forward< Record >( record ) );
             !recorded )
        {
            this->abandon_frame(
                frame,
                swapchain,
                settings.submit_queue,
                UnwaitedSemaphore::ImageAvailable
            );
            return std::unexpected( recorded.error( ) );
        }

        if ( auto submitted = this->submit_for_present( frame, settings ); !submitted )
        {
            this->abandon_frame(
                frame,
                swapchain,
                settings.submit_queue,
                UnwaitedSemaphore::ImageAvailable
            );
            return std::unexpected( submitted.error( ) );
        }

        auto status = this->present_frame( frame, swapchain, settings.present_queue );
        if ( !status )
        {
            // The submitted commands waited for the image, but nothing waited for them.
            this->abandon_frame(
                frame,
                swapchain,
                settings.submit_queue,
                UnwaitedSemaphore::RenderFinished
            );
            return status;
        }
        this->increment_frame( );

        return status;
    }

    /// \brief Runs one frame that isn't presented (e.g. a compute pass).
    ///
    /// Waits for this frame slot's previous work, calls `record` to record the commands,
    /// submits them and moves on to the next frame slot. Returns a semaphore that is
    /// signaled when the submitted work finishes. Something has to wait for it before
    /// this frame slot comes around again: pass it to the next `submit_frame` or
    /// `render_frame` in `wait_until_signaled`.
    template < RecordsFrame Record >
    auto submit_frame( SubmitFrameSettings const& settings, Record&& record )
        -> utils::Result< vk::Semaphore >
    {
        LTB_CHECK( auto const frame, this->start_frame( settings.commands ) );

        // Nothing has been submitted yet, so after an error here the slot is used again.
        LTB_CHECK(
            this->record_commands( frame, settings.commands, std::forward< Record >( record ) )
        );

        auto const finished = this->get_frame_objects( ).frame_semaphore;
        LTB_CHECK(
            this->submit( frame, settings.wait_until_signaled, { finished }, settings.submit_queue )
        );
        this->increment_frame( );

        return finished;
    }

    /// \brief The current frame slot's objects.
    auto get_frame_objects( ) -> FrameObjects;

    /// \brief A frame slot's objects, e.g. to record its command buffer once, up front.
    auto get_frame_objects( uint32 frame_index ) -> utils::Result< FrameObjects >;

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

    /// \brief Waits for this frame slot's previous work, then acquires the next swapchain
    ///        image. Returns `std::nullopt` if the swapchain is out of date. `submit_queue`
    ///        is used to finish cleaning up after an earlier frame, if that is needed.
    auto start_frame( Swapchain const& swapchain, FrameCommands commands, vk::Queue submit_queue )
        -> utils::Result< std::optional< FrameInfo > >;

    /// \brief Waits for this frame slot's previous work.
    auto start_frame( FrameCommands commands ) -> utils::Result< FrameInfo >;

    // Begin and end recording, unless the commands were recorded once.
    auto begin_commands( FrameInfo const& frame, FrameCommands commands ) -> utils::Result< void >;
    auto end_commands( FrameInfo const& frame, FrameCommands commands ) -> utils::Result< void >;

    /// \brief Calls `record` between `begin_commands` and `end_commands`.
    template < RecordsFrame Record >
    auto record_commands( FrameInfo const& frame, FrameCommands const commands, Record&& record )
        -> utils::Result< void >
    {
        LTB_CHECK( this->begin_commands( frame, commands ) );
        LTB_CHECK( std::invoke( std::forward< Record >( record ), frame ) );
        LTB_CHECK( this->end_commands( frame, commands ) );
        return utils::success( );
    }

    /// \brief The semaphore of an abandoned frame that was signaled (or will be) without
    ///        anything waiting for it.
    enum class UnwaitedSemaphore
    {
        /// \brief Acquiring the image signals it, and the commands that wait for it were
        ///        never submitted.
        ImageAvailable,

        /// \brief The submitted commands signal it, and the image was never presented.
        RenderFinished,
    };

    /// \brief Makes a frame that failed after its swapchain image was acquired safe to
    ///        leave behind: the frame slot can be used again, and `swapchain` is refused
    ///        until it is rebuilt (which is what disposes of the acquired image).
    auto abandon_frame(
        FrameInfo const&  frame,
        Swapchain const&  swapchain,
        vk::Queue const&  submit_queue,
        UnwaitedSemaphore unwaited
    ) -> void;

    /// \brief Waits for the semaphores in `unwaited_semaphores_` with a batch that has no
    ///        commands, and for that batch to finish, so they can be signaled again.
    auto wait_for_unwaited_semaphores( vk::Queue const& submit_queue ) -> utils::Result< void >;

    /// \brief Submits the frame so it waits for its swapchain image (and anything in the
    ///        settings) and signals the semaphore `present_frame` waits for.
    auto submit_for_present( FrameInfo const& frame, RenderFrameSettings const& settings )
        -> utils::Result< void >;

    auto submit(
        FrameInfo const&                        frame,
        std::vector< SemaphoreAndStage > const& wait_until_signaled,
        std::vector< vk::Semaphore > const&     signal_when_finished,
        vk::Queue const&                        submit_queue
    ) -> utils::Result< void >;

    /// \brief The semaphore that says the frame's swapchain image is ready to present.
    auto get_present_semaphore( FrameInfo const& frame ) -> utils::Result< vk::Semaphore >;

    /// \brief Presents the frame's swapchain image. `NeedsRebuild` means the swapchain no
    ///        longer matches the surface (out of date or suboptimal) and should be rebuilt.
    auto present_frame(
        FrameInfo const& frame,
        Swapchain const& swapchain,
        vk::Queue const& present_queue
    ) -> utils::Result< SwapchainStatus >;

    auto increment_frame( ) -> void;

    /// \brief The device everything here was created from (not owned).
    vk::Device device_;

    /// \brief The swapchain a frame was abandoned on, until a different one is used.
    vk::SwapchainKHR abandoned_swapchain_ = nullptr;

    /// \brief Semaphores of abandoned frames that are signaled but couldn't be waited for
    ///        yet. A binary semaphore can't be signaled again until something waits for it.
    std::vector< vk::Semaphore > unwaited_semaphores_ = { };

    /// \brief The current frame slot's fence was reset for a submission that failed, so
    ///        nothing will signal it and waiting for it would never end. Only the current
    ///        slot can be in this state: a failed frame doesn't move to the next slot.
    bool fence_reset_without_submit_ = false;

    // The command buffers are destroyed before their pool (member order).
    CommandPool                  command_pool_;
    std::vector< CommandBuffer > command_buffers_;
    std::vector< Fence >         frame_fences_;
    std::vector< Semaphore >     frame_semaphores_;

    uint32 frame_index_ = 0U;

    std::vector< Semaphore > image_semaphores_;
};

} // namespace ltb::vlk::objs
