// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/rt/acceleration_structure.hpp"

// project
#include "alignment.hpp"
#include "ltb/vlk/buffer_utils.hpp"
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/command_buffer.hpp"
#include "ltb/vlk/command_pool.hpp"

// external
#include <spdlog/spdlog.h>

// standard
#include <cstring>
#include <utility>

namespace ltb::vlk
{

AccelerationStructure::AccelerationStructure(
    vk::Device const                   device,
    RayTracingFunctions const&         functions,
    objs::VulkanBuffer                 storage,
    vk::AccelerationStructureKHR const acceleration_structure
)
    : device_( device )
    , functions_( functions )
    , storage_( std::move( storage ) )
    , acceleration_structure_( acceleration_structure )
{
}

AccelerationStructure::AccelerationStructure( AccelerationStructure&& other ) noexcept
    : device_( other.device_ )
    , functions_( other.functions_ )
    , storage_( std::move( other.storage_ ) )
    , acceleration_structure_( std::exchange( other.acceleration_structure_, nullptr ) )
    , device_address_( other.device_address_ )
{
}

auto AccelerationStructure::operator=( AccelerationStructure&& other ) noexcept
    -> AccelerationStructure&
{
    if ( this != &other )
    {
        this->destroy( );
        device_                 = other.device_;
        functions_              = other.functions_;
        storage_                = std::move( other.storage_ );
        acceleration_structure_ = std::exchange( other.acceleration_structure_, nullptr );
        device_address_         = other.device_address_;
    }
    return *this;
}

AccelerationStructure::~AccelerationStructure( )
{
    this->destroy( );
}

auto AccelerationStructure::destroy( ) -> void
{
    if ( acceleration_structure_ )
    {
        device_.destroyAccelerationStructureKHR( acceleration_structure_, nullptr, functions_ );
        acceleration_structure_ = nullptr;
    }
}

auto AccelerationStructure::create_bottom_level(
    objs::VulkanGpu const&     gpu,
    RayTracingFunctions const& functions,
    CommandPool const&         command_pool,
    vk::Queue const            queue,
    TriangleGeometry const&    triangles
) -> utils::Result< AccelerationStructure >
{
    LTB_CHECK_VALID(
        ( triangles.vertex_count > 0U ) && ( triangles.triangle_count > 0U ),
        "TriangleGeometry needs at least one vertex and one triangle"
    );
    LTB_CHECK_VALID(
        ( 0U != triangles.vertices ) && ( 0U != triangles.indices ),
        "TriangleGeometry::vertices and indices have to be the addresses of the mesh's "
        "buffers (see vlk::buffer_device_address)"
    );
    LTB_CHECK_VALID(
        triangles.vertex_stride > 0U,
        "TriangleGeometry::vertex_stride has to be set (the size of one vertex in bytes)"
    );

    auto const triangles_data
        = vk::AccelerationStructureGeometryTrianglesDataKHR{ }
              .setVertexFormat( vk::Format::eR32G32B32Sfloat )
              .setVertexData(
                  vk::DeviceOrHostAddressConstKHR{ }.setDeviceAddress( triangles.vertices )
              )
              .setVertexStride( triangles.vertex_stride )
              .setMaxVertex( triangles.vertex_count - 1U )
              .setIndexType( vk::IndexType::eUint32 )
              .setIndexData(
                  vk::DeviceOrHostAddressConstKHR{ }.setDeviceAddress( triangles.indices )
              );

    auto const geometry
        = vk::AccelerationStructureGeometryKHR{ }
              .setGeometryType( vk::GeometryTypeKHR::eTriangles )
              .setGeometry(
                  vk::AccelerationStructureGeometryDataKHR{ }.setTriangles( triangles_data )
              )
              .setFlags( vk::GeometryFlagBitsKHR::eOpaque );

    return build(
        gpu,
        functions,
        command_pool,
        queue,
        vk::AccelerationStructureTypeKHR::eBottomLevel,
        geometry,
        triangles.triangle_count
    );
}

auto AccelerationStructure::create_top_level(
    objs::VulkanGpu const&                                     gpu,
    RayTracingFunctions const&                                 functions,
    CommandPool const&                                         command_pool,
    vk::Queue const                                            queue,
    std::vector< vk::AccelerationStructureInstanceKHR > const& instances
) -> utils::Result< AccelerationStructure >
{
    LTB_CHECK_VALID(
        !instances.empty( ),
        "A top level acceleration structure needs at least one instance"
    );

    // The build reads the instances from a buffer, which is only needed until it finishes.
    auto const instances_size = instances.size( ) * sizeof( vk::AccelerationStructureInstanceKHR );
    LTB_CHECK(
        auto const instance_buffer,
        objs::VulkanBuffer::create(
            gpu,
            {
                .layout = { .total_size = instances_size },
                .buffer_usage
                = vk::BufferUsageFlagBits::eShaderDeviceAddress
                | vk::BufferUsageFlagBits::eAccelerationStructureBuildInputReadOnlyKHR,
                .memory_properties  = vk::MemoryPropertyFlagBits::eHostVisible
                                    | vk::MemoryPropertyFlagBits::eHostCoherent,
                .store_mapped_value = true,
            }
        )
    );
    std::memcpy( instance_buffer.mapped_data( ), instances.data( ), instances_size );

    auto const instances_data
        = vk::AccelerationStructureGeometryInstancesDataKHR{ }.setArrayOfPointers( false ).setData(
            vk::DeviceOrHostAddressConstKHR{ }.setDeviceAddress(
                buffer_device_address( gpu.device( ), instance_buffer.buffer( ) )
            )
        );

    auto const geometry
        = vk::AccelerationStructureGeometryKHR{ }
              .setGeometryType( vk::GeometryTypeKHR::eInstances )
              .setGeometry(
                  vk::AccelerationStructureGeometryDataKHR{ }.setInstances( instances_data )
              )
              .setFlags( vk::GeometryFlagBitsKHR::eOpaque );

    return build(
        gpu,
        functions,
        command_pool,
        queue,
        vk::AccelerationStructureTypeKHR::eTopLevel,
        geometry,
        static_cast< uint32 >( instances.size( ) )
    );
}

auto AccelerationStructure::build(
    objs::VulkanGpu const&                      gpu,
    RayTracingFunctions const&                  functions,
    CommandPool const&                          command_pool,
    vk::Queue const                             queue,
    vk::AccelerationStructureTypeKHR const      type,
    vk::AccelerationStructureGeometryKHR const& geometry,
    uint32 const                                primitive_count
) -> utils::Result< AccelerationStructure >
{
    auto const& device = gpu.device( );

    auto build_info = vk::AccelerationStructureBuildGeometryInfoKHR{ }
                          .setType( type )
                          .setFlags( vk::BuildAccelerationStructureFlagBitsKHR::ePreferFastTrace )
                          .setMode( vk::BuildAccelerationStructureModeKHR::eBuild )
                          .setGeometries( geometry );

    auto const sizes = device.get( ).getAccelerationStructureBuildSizesKHR(
        vk::AccelerationStructureBuildTypeKHR::eDevice,
        build_info,
        primitive_count,
        functions
    );

    LTB_CHECK(
        auto storage,
        objs::VulkanBuffer::create(
            gpu,
            {
                .layout            = { .total_size = sizes.accelerationStructureSize },
                .buffer_usage      = vk::BufferUsageFlagBits::eAccelerationStructureStorageKHR
                                   | vk::BufferUsageFlagBits::eShaderDeviceAddress,
                .memory_properties = vk::MemoryPropertyFlagBits::eDeviceLocal,
            }
        )
    );

    VK_CHECK(
        auto const vk_acceleration_structure,
        device.get( ).createAccelerationStructureKHR(
            vk::AccelerationStructureCreateInfoKHR{ }
                .setBuffer( storage.buffer( ).get( ) )
                .setSize( sizes.accelerationStructureSize )
                .setType( type ),
            nullptr,
            functions
        )
    );
    spdlog::debug( "vk::createAccelerationStructureKHR()" );

    // Owned from here on, so a failed build destroys it again.
    auto acceleration_structure = AccelerationStructure{
        device.get( ),
        functions,
        std::move( storage ),
        vk_acceleration_structure,
    };

    // Working memory for the build. Its address has to be aligned, and a buffer's start
    // isn't guaranteed to be, so there is room to move it forward.
    auto const scratch_alignment
        = vk::DeviceSize{ device.physical_device( )
                              .get( )
                              .getProperties2<
                                  vk::PhysicalDeviceProperties2,
                                  vk::PhysicalDeviceAccelerationStructurePropertiesKHR >( )
                              .get< vk::PhysicalDeviceAccelerationStructurePropertiesKHR >( )
                              .minAccelerationStructureScratchOffsetAlignment };
    LTB_CHECK(
        auto const scratch,
        objs::VulkanBuffer::create(
            gpu,
            {
                .layout            = { .total_size = sizes.buildScratchSize + scratch_alignment },
                .buffer_usage      = vk::BufferUsageFlagBits::eStorageBuffer
                                   | vk::BufferUsageFlagBits::eShaderDeviceAddress,
                .memory_properties = vk::MemoryPropertyFlagBits::eDeviceLocal,
            }
        )
    );
    auto const scratch_address
        = align_up( buffer_device_address( device, scratch.buffer( ) ), scratch_alignment );

    build_info.setDstAccelerationStructure( acceleration_structure.get( ) )
        .setScratchData( vk::DeviceOrHostAddressKHR{ }.setDeviceAddress( scratch_address ) );

    auto const build_range
        = vk::AccelerationStructureBuildRangeInfoKHR{ }.setPrimitiveCount( primitive_count );
    auto const* build_ranges = &build_range;

    LTB_CHECK( auto const tmp_command_buffer, CommandBuffer::create( device, command_pool ) );
    auto const& command_buffer = tmp_command_buffer.get( );

    VK_CHECK( command_buffer.begin(
        vk::CommandBufferBeginInfo{ }.setFlags( vk::CommandBufferUsageFlagBits::eOneTimeSubmit )
    ) );
    command_buffer.buildAccelerationStructuresKHR( build_info, build_ranges, functions );
    VK_CHECK( command_buffer.end( ) );

    VK_CHECK( queue.submit( vk::SubmitInfo{ }.setCommandBuffers( command_buffer ), nullptr ) );
    VK_CHECK( queue.waitIdle( ) );

    acceleration_structure.device_address_ = device.get( ).getAccelerationStructureAddressKHR(
        vk::AccelerationStructureDeviceAddressInfoKHR{ }.setAccelerationStructure(
            acceleration_structure.get( )
        ),
        functions
    );

    return acceleration_structure;
}

auto AccelerationStructure::get( ) const -> vk::AccelerationStructureKHR const&
{
    return acceleration_structure_;
}

auto AccelerationStructure::device_address( ) const -> vk::DeviceAddress
{
    return device_address_;
}

auto make_instance(
    AccelerationStructure const& bottom_level,
    glm::mat4 const&             world_from_object,
    uint32 const                 custom_index
) -> vk::AccelerationStructureInstanceKHR
{
    // Vulkan wants the top three rows, row by row. GLM matrices are indexed by column first.
    auto transform = vk::TransformMatrixKHR{ };
    for ( auto row = 0U; row < 3U; ++row )
    {
        for ( auto column = 0U; column < 4U; ++column )
        {
            transform.matrix[ row ][ column ]
                = world_from_object[ static_cast< glm::length_t >( column ) ]
                                   [ static_cast< glm::length_t >( row ) ];
        }
    }

    constexpr auto custom_index_bits = 0x00FF'FFFFU;
    constexpr auto visible_to_all    = 0xFFU;

    return vk::AccelerationStructureInstanceKHR{ }
        .setTransform( transform )
        .setInstanceCustomIndex( custom_index & custom_index_bits )
        .setMask( visible_to_all )
        .setInstanceShaderBindingTableRecordOffset( 0U )
        .setFlags( vk::GeometryInstanceFlagBitsKHR::eTriangleFacingCullDisable )
        .setAccelerationStructureReference( bottom_level.device_address( ) );
}

} // namespace ltb::vlk
