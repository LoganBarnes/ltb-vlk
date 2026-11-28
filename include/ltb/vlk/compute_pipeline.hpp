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

class ComputePipeline
{
public:
    static auto create(
        Device const&         device,
        ShaderModule const&   shader_module,
        PipelineLayout const& pipeline_layout
    ) -> utils::Result< ComputePipeline >;

    [[nodiscard( "Const getter" )]]
    auto get( ) const -> vk::Pipeline const&;
    auto get( ) -> vk::Pipeline&;

private:
    explicit ComputePipeline( vk::UniquePipeline pipeline );

    vk::UniquePipeline pipeline_;
};

} // namespace ltb::vlk
