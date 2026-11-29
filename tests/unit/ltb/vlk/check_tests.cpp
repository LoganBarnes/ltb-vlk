// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/vlk/check.hpp"

// project
#include "ltb/utils/result.hpp"

// external
#include <gtest/gtest.h>

namespace ltb::vlk
{
namespace
{

/// \brief Checks `result` with `VK_CHECK`, the way library code checks a Vulkan call.
auto check( vk::Result const result ) -> utils::Result< void >
{
    VK_CHECK( result );
    return utils::success( );
}

auto make_result_value( vk::Result const result ) -> vk::ResultValue< int >
{
    return { result, 3 };
}

/// \brief Checks a call that also returns a value.
auto check_value( vk::Result const result ) -> utils::Result< int >
{
    VK_CHECK( auto const value, make_result_value( result ) );
    return value;
}

TEST( VkCheckTest, ALostDeviceHasItsOwnKind )
{
    auto const checked = check( vk::Result::eErrorDeviceLost );

    ASSERT_FALSE( checked.has_value( ) );
    EXPECT_EQ( checked.error( ).kind( ), utils::Error::Kind::DeviceLost );
    EXPECT_NE(
        checked.error( ).error_message( ).find( vk::to_string( vk::Result::eErrorDeviceLost ) ),
        std::string::npos
    ) << checked.error( ).error_message( );
}

TEST( VkCheckTest, OtherFailuresAreGeneral )
{
    auto const checked = check( vk::Result::eErrorOutOfDeviceMemory );

    ASSERT_FALSE( checked.has_value( ) );
    EXPECT_EQ( checked.error( ).kind( ), utils::Error::Kind::General );
}

TEST( VkCheckTest, CallsThatReturnAValueReportALostDeviceToo )
{
    auto const checked = check_value( vk::Result::eErrorDeviceLost );
    ASSERT_FALSE( checked.has_value( ) );
    EXPECT_EQ( checked.error( ).kind( ), utils::Error::Kind::DeviceLost );

    auto const value = check_value( vk::Result::eSuccess );
    ASSERT_TRUE( value.has_value( ) ) << value.error( ).error_message( );
    EXPECT_EQ( value.value( ), 3 );
}

TEST( VkCheckTest, AddingToTheMessageKeepsTheKind )
{
    auto const checked = check( vk::Result::eErrorDeviceLost );
    ASSERT_FALSE( checked.has_value( ) );

    auto const appended = utils::Error::append_message( checked.error( ), "while rendering" );
    EXPECT_EQ( appended.kind( ), utils::Error::Kind::DeviceLost );
}

} // namespace
} // namespace ltb::vlk
