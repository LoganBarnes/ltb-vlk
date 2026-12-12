// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/rt/acceleration_structure.hpp"

// project
#include "ltb/rt/ray_tracing_gpu_fixture.hpp"

// external
#include <glm/gtc/matrix_transform.hpp>

namespace ltb::vlk
{
namespace
{

using AccelerationStructureTest = RayTracingGpuTest;

TEST_F( AccelerationStructureTest, BuildsBothLevels )
{
    auto const mesh = create_triangle_mesh( gpu( ) );
    ASSERT_TRUE( mesh.has_value( ) ) << mesh.error( ).error_message( );

    auto const bottom_level = AccelerationStructure::create_bottom_level(
        gpu( ),
        functions( ),
        command_pool( ),
        queue( ),
        mesh->geometry( gpu( ) )
    );
    ASSERT_TRUE( bottom_level.has_value( ) ) << bottom_level.error( ).error_message( );
    EXPECT_TRUE( bottom_level->get( ) );
    EXPECT_NE( bottom_level->device_address( ), 0U );

    auto const top_level = AccelerationStructure::create_top_level(
        gpu( ),
        functions( ),
        command_pool( ),
        queue( ),
        {
            make_instance( bottom_level.value( ), glm::identity< glm::mat4 >( ), 0U ),
            make_instance( bottom_level.value( ), glm::identity< glm::mat4 >( ), 1U ),
        }
    );
    ASSERT_TRUE( top_level.has_value( ) ) << top_level.error( ).error_message( );
    EXPECT_TRUE( top_level->get( ) );
}

// A structure that is destroyed twice, or not at all, is a validation error, which fails
// the test.
TEST_F( AccelerationStructureTest, MovingHandsOverTheStructure )
{
    auto const mesh = create_triangle_mesh( gpu( ) );
    ASSERT_TRUE( mesh.has_value( ) ) << mesh.error( ).error_message( );

    auto const create = [ & ]( ) {
        return AccelerationStructure::create_bottom_level(
            gpu( ),
            functions( ),
            command_pool( ),
            queue( ),
            mesh->geometry( gpu( ) )
        );
    };

    auto first = create( );
    ASSERT_TRUE( first.has_value( ) ) << first.error( ).error_message( );
    auto second = create( );
    ASSERT_TRUE( second.has_value( ) ) << second.error( ).error_message( );

    auto const first_handle  = first->get( );
    auto const first_address = first->device_address( );

    auto constructed = AccelerationStructure{ std::move( first.value( ) ) };
    EXPECT_EQ( constructed.get( ), first_handle );
    EXPECT_EQ( constructed.device_address( ), first_address );

    // Destroys the structure `second` had, and takes over the other one.
    second.value( ) = std::move( constructed );
    EXPECT_EQ( second->get( ), first_handle );
    EXPECT_EQ( second->device_address( ), first_address );
}

TEST_F( AccelerationStructureTest, BottomLevelNeedsTriangles )
{
    auto const mesh = create_triangle_mesh( gpu( ) );
    ASSERT_TRUE( mesh.has_value( ) ) << mesh.error( ).error_message( );

    auto no_triangles           = mesh->geometry( gpu( ) );
    no_triangles.triangle_count = 0U;

    auto no_vertices         = mesh->geometry( gpu( ) );
    no_vertices.vertex_count = 0U;

    auto no_stride          = mesh->geometry( gpu( ) );
    no_stride.vertex_stride = 0U;

    auto no_addresses     = mesh->geometry( gpu( ) );
    no_addresses.vertices = 0U;

    for ( auto const& geometry : { no_triangles, no_vertices, no_stride, no_addresses } )
    {
        EXPECT_FALSE(
            AccelerationStructure::
                create_bottom_level( gpu( ), functions( ), command_pool( ), queue( ), geometry )
                    .has_value( )
        );
    }
}

TEST_F( AccelerationStructureTest, TopLevelNeedsAnInstance )
{
    EXPECT_FALSE(
        AccelerationStructure::
            create_top_level( gpu( ), functions( ), command_pool( ), queue( ), { } )
                .has_value( )
    );
}

TEST_F( AccelerationStructureTest, InstanceHasItsTransformAndIndex )
{
    auto const mesh = create_triangle_mesh( gpu( ) );
    ASSERT_TRUE( mesh.has_value( ) ) << mesh.error( ).error_message( );

    auto const bottom_level = AccelerationStructure::create_bottom_level(
        gpu( ),
        functions( ),
        command_pool( ),
        queue( ),
        mesh->geometry( gpu( ) )
    );
    ASSERT_TRUE( bottom_level.has_value( ) ) << bottom_level.error( ).error_message( );

    auto const world_from_object
        = glm::translate( glm::identity< glm::mat4 >( ), glm::vec3( 1.0F, 2.0F, 3.0F ) );

    // Only 24 bits of the index fit in an instance.
    auto const instance = make_instance( bottom_level.value( ), world_from_object, 0xFF00'0007U );

    EXPECT_EQ( instance.instanceCustomIndex, 7U );
    EXPECT_EQ( instance.accelerationStructureReference, bottom_level->device_address( ) );

    // Row by row, so the translation is the last value of each row.
    EXPECT_EQ( instance.transform.matrix[ 0 ][ 0 ], 1.0F );
    EXPECT_EQ( instance.transform.matrix[ 0 ][ 3 ], 1.0F );
    EXPECT_EQ( instance.transform.matrix[ 1 ][ 3 ], 2.0F );
    EXPECT_EQ( instance.transform.matrix[ 2 ][ 3 ], 3.0F );
    EXPECT_EQ( instance.transform.matrix[ 2 ][ 0 ], 0.0F );
}

} // namespace
} // namespace ltb::vlk
