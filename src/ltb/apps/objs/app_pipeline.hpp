// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/vlk/fwd.hpp"
#include "ltb/vlk/objs/fwd.hpp"
#include "ltb/vlk/objs/vulkan_buffer.hpp"
#include "ltb/vlk/objs/vulkan_graphics_pipeline.hpp"

// external
#include <glm/gtc/matrix_transform.hpp>

// standard
#include <list>

namespace ltb
{
struct ObjsAppPipelineSettings
{
    uint32                         frame_count = 0U;
    vlk::objs::VulkanBuffer const& camera_ubo;
};

class ObjsAppPipeline
{
public:
    using VertexPosition                      = glm::vec3;
    static constexpr auto position_size_bytes = sizeof( VertexPosition );
    static constexpr auto position_format     = vk::Format::eR32G32B32Sfloat;

    using VertexColor                      = glm::vec3;
    static constexpr auto color_size_bytes = sizeof( VertexColor );
    static constexpr auto color_format     = vk::Format::eR32G32B32Sfloat;

    using VertexIndex                      = uint32;
    static constexpr auto index_size_bytes = sizeof( VertexIndex );
    static constexpr auto index_type       = vk::IndexType::eUint32;

    struct TriangleMesh
    {
        std::vector< VertexPosition > positions = { };
        std::vector< VertexColor >    colors    = { };
        std::vector< VertexIndex >    indices   = { };
    };

    struct MeshPushConstants
    {
        glm::mat4 transform = glm::identity< glm::mat4 >( );
    };

    static auto create(
        vlk::objs::VulkanGpu const&          gpu,
        vlk::objs::VulkanPresentation const& presentation,
        ObjsAppPipelineSettings const&       settings
    ) -> utils::Result< ObjsAppPipeline >;

    /// \brief Uploads a mesh to the GPU so `draw_meshes()` renders it. The returned push
    ///        constants stay valid (and can be changed) for as long as this object exists.
    auto add_mesh(
        vlk::objs::VulkanGpu const& gpu,
        TriangleMesh const&         mesh,
        vlk::CommandPool const&     command_pool,
        vk::Queue const&            queue
    ) -> utils::Result< MeshPushConstants* >;

    auto draw_meshes( vlk::objs::FrameInfo const& frame ) -> utils::Result< void >;

    [[nodiscard( "Const getter" )]]
    auto pipeline( ) const -> vlk::objs::VulkanGraphicsPipeline const&;
    auto pipeline( ) -> vlk::objs::VulkanGraphicsPipeline&;

private:
    struct MeshAndUniforms
    {
        vlk::objs::VulkanBuffer vbo;
        uint32                  index_count    = 0U;
        MeshPushConstants       push_constants = { };
    };

    explicit ObjsAppPipeline( vlk::objs::VulkanGraphicsPipeline pipeline );

    vlk::objs::VulkanGraphicsPipeline pipeline_;

    // A list, so the push constants `add_mesh()` hands out stay where they are.
    std::list< MeshAndUniforms > mesh_data_ = { };

    auto draw_mesh( MeshAndUniforms const& mesh_data, vlk::objs::FrameInfo const& frame )
        -> utils::Result< void >;
};

} // namespace ltb
