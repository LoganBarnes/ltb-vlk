// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/rt/ray_tracing_functions.hpp"
#include "ltb/vlk/objs/vulkan_buffer.hpp"

// external
#include <glm/glm.hpp>

// standard
#include <vector>

namespace ltb::vlk
{

/// \brief An indexed triangle mesh in buffers on the GPU. Both buffers need the usage
///        flags `eShaderDeviceAddress` and `eAccelerationStructureBuildInputReadOnlyKHR`
///        (see `buffer_device_address`), and are only read while the structure is built.
struct TriangleGeometry
{
    /// \brief Where the first vertex's position is: three 32 bit floats.
    vk::DeviceAddress vertices = 0U;
    /// \brief Bytes from one vertex's position to the next.
    vk::DeviceSize vertex_stride = 0U;
    uint32         vertex_count  = 0U;

    /// \brief Where the first index is. Indices are 32 bit, and every three are a triangle.
    vk::DeviceAddress indices        = 0U;
    uint32            triangle_count = 0U;
};

/// \brief What rays are traced against: geometry (a bottom level structure), or instances
///        of bottom level structures placed in the world (a top level structure, which is
///        what shaders trace rays into).
class AccelerationStructure
{
public:
    /// \brief Builds a structure from a triangle mesh, and waits for the build to finish.
    ///        `command_pool` has to be for the queue family `queue` belongs to.
    static auto create_bottom_level(
        objs::VulkanGpu const&     gpu,
        RayTracingFunctions const& functions,
        CommandPool const&         command_pool,
        vk::Queue                  queue,
        TriangleGeometry const&    triangles
    ) -> utils::Result< AccelerationStructure >;

    /// \brief Builds a structure from instances of bottom level structures (see
    ///        `make_instance`), and waits for the build to finish. The bottom level
    ///        structures have to exist for as long as this one is used.
    static auto create_top_level(
        objs::VulkanGpu const&                                     gpu,
        RayTracingFunctions const&                                 functions,
        CommandPool const&                                         command_pool,
        vk::Queue                                                  queue,
        std::vector< vk::AccelerationStructureInstanceKHR > const& instances
    ) -> utils::Result< AccelerationStructure >;

    ~AccelerationStructure( );

    // No copy
    AccelerationStructure( AccelerationStructure const& )                    = delete;
    auto operator=( AccelerationStructure const& ) -> AccelerationStructure& = delete;

    AccelerationStructure( AccelerationStructure&& other ) noexcept;
    auto operator=( AccelerationStructure&& other ) noexcept -> AccelerationStructure&;

    [[nodiscard( "Const getter" )]]
    auto get( ) const -> vk::AccelerationStructureKHR const&;

    /// \brief What an instance uses to refer to this (bottom level) structure.
    [[nodiscard( "Const getter" )]]
    auto device_address( ) const -> vk::DeviceAddress;

private:
    AccelerationStructure(
        vk::Device                   device,
        RayTracingFunctions const&   functions,
        objs::VulkanBuffer           storage,
        vk::AccelerationStructureKHR acceleration_structure
    );

    /// \brief Creates a structure big enough for `primitive_count` primitives of
    ///        `geometry`, and builds it.
    static auto build(
        objs::VulkanGpu const&                      gpu,
        RayTracingFunctions const&                  functions,
        CommandPool const&                          command_pool,
        vk::Queue                                   queue,
        vk::AccelerationStructureTypeKHR            type,
        vk::AccelerationStructureGeometryKHR const& geometry,
        uint32                                      primitive_count
    ) -> utils::Result< AccelerationStructure >;

    auto destroy( ) -> void;

    /// \brief The device the structure was created from (not owned).
    vk::Device          device_;
    RayTracingFunctions functions_;

    // The structure lives in the buffer, so it is destroyed first (see the destructor).
    objs::VulkanBuffer           storage_;
    vk::AccelerationStructureKHR acceleration_structure_;
    vk::DeviceAddress            device_address_ = 0U;
};

/// \brief An instance of a bottom level structure for `create_top_level`.
/// \param world_from_object Where the instance is. Only the top three rows are used.
/// \param custom_index A value shaders read as `gl_InstanceCustomIndexEXT`, to tell
///                     instances apart. Only the lowest 24 bits are kept.
[[nodiscard( "Const computation" )]]
auto make_instance(
    AccelerationStructure const& bottom_level,
    glm::mat4 const&             world_from_object,
    uint32                       custom_index
) -> vk::AccelerationStructureInstanceKHR;

} // namespace ltb::vlk
