// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/utils/result.hpp"
#include "ltb/vlk/fwd.hpp"
#include "ltb/vlk/physical_device.hpp"
#include "ltb/vlk/queue_types.hpp"
#include "ltb/vlk/vulkan.hpp"

namespace ltb::vlk
{

class Device
{
public:
    /// \brief Creates a logical device for the selected GPU. The device keeps its own copy
    ///        of `physical_device`, available from `physical_device()`.
    static auto create( PhysicalDevice physical_device ) -> utils::Result< Device >;

    [[nodiscard( "Const getter" )]]
    auto get( ) const -> vk::Device const&;
    auto get( ) -> vk::Device&;

    [[nodiscard( "Const getter" )]]
    auto physical_device( ) const -> PhysicalDevice const&;

    [[nodiscard( "Const getter" )]]
    auto queues( ) const -> QueueMap const&;

    /// \brief True if `vk::PresentModeKHR::eFifoLatestReady` can be used with this device
    ///        (the extension is enabled and the GPU supports the feature).
    [[nodiscard( "Const getter" )]]
    auto fifo_latest_ready_enabled( ) const -> bool;

private:
    Device(
        PhysicalDevice   physical_device,
        vk::UniqueDevice device,
        QueueMap         queues,
        bool             fifo_latest_ready_enabled
    );

    PhysicalDevice   physical_device_;
    vk::UniqueDevice device_;
    QueueMap         queues_;
    bool             fifo_latest_ready_enabled_;
};

} // namespace ltb::vlk
