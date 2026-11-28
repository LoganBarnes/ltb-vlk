// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/utils/result.hpp"
#include "ltb/vlk/fwd.hpp"
#include "ltb/vlk/vulkan.hpp"

namespace ltb::vlk
{

struct SemaphoreSettings
{
    vk::SemaphoreCreateFlags flags = { };
};

class Semaphore
{
public:
    static auto create( Device const& device, SemaphoreSettings settings = { } )
        -> utils::Result< Semaphore >;

    /// \brief For objects that only keep the device's handle.
    static auto create( vk::Device device, SemaphoreSettings settings = { } )
        -> utils::Result< Semaphore >;

    [[nodiscard( "Const getter" )]]
    auto get( ) const -> vk::Semaphore const&;
    auto get( ) -> vk::Semaphore&;

private:
    Semaphore( SemaphoreSettings settings, vk::UniqueSemaphore semaphore );

    SemaphoreSettings   settings_;
    vk::UniqueSemaphore semaphore_;
};

} // namespace ltb::vlk
