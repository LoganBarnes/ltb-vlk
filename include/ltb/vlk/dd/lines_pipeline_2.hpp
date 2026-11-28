// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/vlk/dd/mesh_data.hpp"
#include "ltb/vlk/dd/simple_mesh_2.hpp"
#include "ltb/vlk/fwd.hpp"
#include "ltb/vlk/objs/fwd.hpp"
#include "ltb/vlk/objs/vulkan_buffer.hpp"
#include "ltb/vlk/objs/vulkan_graphics_pipeline.hpp"

// standard
#include <list>

namespace ltb::vlk::dd
{
struct LinesPipeline2Settings
{
    uint32                    frame_count = 0U;
    objs::VulkanBuffer const& camera_ubo;
};

class LinesPipeline2
{
public:
    static auto create(
        objs::VulkanGpu const&          gpu,
        objs::VulkanPresentation const& presentation,
        LinesPipeline2Settings const&   settings
    ) -> utils::Result< LinesPipeline2 >;

    /// \brief Uploads a mesh to the GPU so `draw()` renders it. The returned uniforms stay
    ///        valid (and can be changed) until `clear_meshes()` or this object is destroyed.
    auto add_mesh(
        objs::VulkanGpu const& gpu,
        SimpleMesh2 const&     mesh,
        CommandPool const&     command_pool,
        vk::Queue const&       queue
    ) -> utils::Result< SimpleMeshUniforms* >;

    // Waits for the GPU to be idle, then destroys all meshes previously added via
    // `add_mesh()` so new ones can be added in their place.
    auto clear_meshes( ) -> utils::Result< void >;

    auto draw( objs::FrameInfo const& frame ) -> utils::Result< void >;

private:
    using MeshAndUniforms = MeshData< SimpleMeshUniforms >;

    LinesPipeline2( vk::Device device, objs::VulkanGraphicsPipeline pipeline );

    auto draw_mesh( MeshAndUniforms const& mesh_data, objs::FrameInfo const& frame )
        -> utils::Result< void >;

    /// \brief The device everything here was created from (not owned).
    vk::Device device_;

    objs::VulkanGraphicsPipeline pipeline_;

    // A list, so the uniforms `add_mesh()` hands out stay where they are.
    std::list< MeshAndUniforms > mesh_data_ = { };
};

} // namespace ltb::vlk::dd
