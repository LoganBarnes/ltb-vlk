// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/rt/acceleration_structure.hpp"
#include "ltb/rt/ray_tracing_functions.hpp"
#include "ltb/rt/ray_tracing_setup.hpp"
#include "ltb/vlk/buffer_utils.hpp"
#include "ltb/vlk/command_pool.hpp"
#include "ltb/vlk/gpu_commands.hpp"
#include "ltb/vlk/headless_gpu_fixture.hpp"

// external
#include <glm/glm.hpp>

// standard
#include <array>
#include <cstring>
#include <optional>

namespace ltb::vlk
{

/// \brief Creates a windowless device that can trace rays for each test.
///
/// Tests are skipped when no device has the ray tracing extensions, or failed if
/// `LTB_VLK_REQUIRE_GPU=1` (see `HeadlessGpuTest`).
class RayTracingGpuTest : public ::testing::Test
{
protected:
    void SetUp( ) override
    {
        auto settings = objs::VulkanGpuSettings{ };
        enable_ray_tracing( settings );

        auto gpu = objs::VulkanGpu::create( std::move( settings ) );
        if ( !gpu )
        {
            if ( gpu_is_required( ) )
            {
                FAIL( ) << "No Vulkan device that can trace rays (LTB_VLK_REQUIRE_GPU=1): "
                        << gpu.error( ).error_message( );
            }
            GTEST_SKIP( ) << "No Vulkan device that can trace rays: "
                          << gpu.error( ).error_message( );
        }
        gpu_.emplace( std::move( gpu.value( ) ) );

        auto functions = RayTracingFunctions::create( gpu_->device( ) );
        ASSERT_TRUE( functions.has_value( ) ) << functions.error( ).error_message( );
        functions_ = functions.value( );

        auto command_pool = CommandPool::create( gpu_->device( ) );
        ASSERT_TRUE( command_pool.has_value( ) ) << command_pool.error( ).error_message( );
        command_pool_.emplace( std::move( command_pool.value( ) ) );
    }

    // Only valid once `SetUp()` has succeeded (i.e. inside a test that wasn't skipped).

    [[nodiscard( "Const getter" )]]
    auto gpu( ) -> objs::VulkanGpu&
    {
        return gpu_.value( );
    }

    [[nodiscard( "Const getter" )]]
    auto functions( ) const -> RayTracingFunctions const&
    {
        return functions_;
    }

    [[nodiscard( "Const getter" )]]
    auto command_pool( ) const -> CommandPool const&
    {
        return command_pool_.value( );
    }

    [[nodiscard( "Const getter" )]]
    auto queue( ) -> vk::Queue
    {
        return gpu( ).device( ).queues( ).at( QueueType::Graphics );
    }

private:
    // Declared in dependency order, so they are destroyed in reverse.
    std::optional< objs::VulkanGpu > gpu_          = std::nullopt;
    RayTracingFunctions              functions_    = { };
    std::optional< CommandPool >     command_pool_ = std::nullopt;
};

/// \brief One triangle facing +z, centered on the origin, 1 wide and 1 high.
struct TriangleMesh
{
    static constexpr auto positions = std::array{
        glm::vec3{ -0.5F, -0.5F, 0.0F },
        glm::vec3{ +0.5F, -0.5F, 0.0F },
        glm::vec3{ +0.0F, +0.5F, 0.0F },
    };
    static constexpr auto indices = std::array< uint32, 3U >{ 0U, 1U, 2U };

    /// \brief The positions, followed by the indices.
    objs::VulkanBuffer buffer;

    [[nodiscard( "Const computation" )]]
    auto geometry( objs::VulkanGpu const& gpu ) const -> TriangleGeometry
    {
        auto const address = buffer_device_address( gpu.device( ), buffer.buffer( ) );
        return {
            .vertices       = address,
            .vertex_stride  = sizeof( glm::vec3 ),
            .vertex_count   = static_cast< uint32 >( positions.size( ) ),
            .indices        = address + sizeof( positions ),
            .triangle_count = 1U,
        };
    }
};

inline auto create_triangle_mesh( objs::VulkanGpu const& gpu ) -> utils::Result< TriangleMesh >
{
    LTB_CHECK(
        auto buffer,
        create_mapped_buffer(
            gpu,
            sizeof( TriangleMesh::positions ) + sizeof( TriangleMesh::indices ),
            vk::BufferUsageFlagBits::eShaderDeviceAddress
                | vk::BufferUsageFlagBits::eAccelerationStructureBuildInputReadOnlyKHR
        )
    );
    std::memcpy(
        buffer.mapped_data( ),
        TriangleMesh::positions.data( ),
        sizeof( TriangleMesh::positions )
    );
    std::memcpy(
        buffer.mapped_data( ) + sizeof( TriangleMesh::positions ),
        TriangleMesh::indices.data( ),
        sizeof( TriangleMesh::indices )
    );
    return TriangleMesh{ std::move( buffer ) };
}

} // namespace ltb::vlk
