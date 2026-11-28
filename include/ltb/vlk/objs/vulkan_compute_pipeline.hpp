// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/utils/types.hpp"
#include "ltb/vlk/compute_pipeline.hpp"
#include "ltb/vlk/descriptor_set_layout.hpp"
#include "ltb/vlk/descriptor_sets.hpp"
#include "ltb/vlk/objs/fwd.hpp"
#include "ltb/vlk/objs/vulkan_gpu.hpp"
#include "ltb/vlk/pipeline_layout.hpp"
#include "ltb/vlk/shader_module.hpp"

namespace ltb::vlk::objs
{

struct VulkanComputePipelineSettings
{
    ShaderModuleSettings shader_module = { };

    uint32 descriptor_set_count = 0U;

    std::vector< vk::DescriptorSetLayoutBinding > uniform_bindings       = { };
    std::vector< vk::PushConstantRange >          uniform_push_constants = { };
};

class VulkanComputePipeline
{
public:
    static auto create( VulkanGpu const& gpu, VulkanComputePipelineSettings settings )
        -> utils::Result< VulkanComputePipeline >;

    auto bind( vk::CommandBuffer const& command_buffer ) -> void;

    auto bind_descriptor_sets( FrameInfo const& frame ) -> utils::Result< void >;

    [[nodiscard( "Const getter" )]]
    auto shader_module( ) const -> ShaderModule const&;
    auto shader_module( ) -> ShaderModule&;

    [[nodiscard( "Const getter" )]]
    auto descriptor_set_layout( ) const -> DescriptorSetLayout const&;
    auto descriptor_set_layout( ) -> DescriptorSetLayout&;

    [[nodiscard( "Const getter" )]]
    auto descriptor_sets( ) const -> DescriptorSets const&;
    auto descriptor_sets( ) -> DescriptorSets&;

    [[nodiscard( "Const getter" )]]
    auto pipeline_layout( ) const -> PipelineLayout const&;
    auto pipeline_layout( ) -> PipelineLayout&;

    [[nodiscard( "Const getter" )]]
    auto pipeline( ) const -> ComputePipeline const&;
    auto pipeline( ) -> ComputePipeline&;

private:
    VulkanComputePipeline(
        ShaderModule        shader_module,
        DescriptorSetLayout descriptor_set_layout,
        DescriptorSets      descriptor_sets,
        PipelineLayout      pipeline_layout,
        ComputePipeline     pipeline
    );

    // Declared in dependency order, so they are destroyed in reverse.
    ShaderModule        shader_module_;
    DescriptorSetLayout descriptor_set_layout_;
    DescriptorSets      descriptor_sets_;
    PipelineLayout      pipeline_layout_;
    ComputePipeline     pipeline_;
};

} // namespace ltb::vlk::objs
