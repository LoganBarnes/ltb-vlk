// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/utils/error.hpp"
#include "ltb/utils/macro.hpp"
#include "ltb/vlk/vulkan.hpp"

// standard
#include <expected>
#include <string>

namespace ltb::vlk
{

/// \brief An error for a Vulkan call that returned `result`. A lost device gets its own
///        kind (`utils::Error::Kind::DeviceLost`), so callers can tell it apart.
inline auto
make_vulkan_error( utils::SourceLocation location, vk::Result const result, std::string message )
    -> utils::Error
{
    auto const kind = ( vk::Result::eErrorDeviceLost == result ) ? utils::Error::Kind::DeviceLost
                                                                 : utils::Error::Kind::General;
    return utils::Error{
        std::move( location ),
        utils::Error::Severity::Error,
        std::move( message ),
        kind,
    };
}

} // namespace ltb::vlk

/// \brief Like `LTB_MAKE_UNEXPECTED_ERROR`, for a Vulkan call that returned `result`.
#define LTB_MAKE_UNEXPECTED_VULKAN_ERROR( result, ... )                                            \
    ::std::unexpected(                                                                             \
        ::ltb::vlk::                                                                               \
            make_vulkan_error( { __FILE__, __LINE__ }, ( result ), fmt::format( __VA_ARGS__ ) )    \
    )

/// \brief Returns an error if `func` returns an error Result
#define VK_CHECK1( unique_name, func )                                                             \
    do                                                                                             \
    {                                                                                              \
        if ( auto unique_name = ( func ); unique_name != vk::Result::eSuccess )                    \
        {                                                                                          \
            return LTB_MAKE_UNEXPECTED_VULKAN_ERROR(                                               \
                unique_name,                                                                       \
                "{} failed: {}",                                                                   \
                #func,                                                                             \
                vk::to_string( unique_name )                                                       \
            );                                                                                     \
        }                                                                                          \
    } while ( false )

/// \brief Returns an error if `func` returns an
///        error, otherwise assigns the result to `var`.
#define VK_CHECK2( unique_name, var, func )                                                        \
    auto&& unique_name = ( func );                                                                 \
    if ( unique_name.result != vk::Result::eSuccess )                                              \
    {                                                                                              \
        return LTB_MAKE_UNEXPECTED_VULKAN_ERROR(                                                   \
            unique_name.result,                                                                    \
            "{} failed: {}",                                                                       \
            #func,                                                                                 \
            vk::to_string( unique_name.result )                                                    \
        );                                                                                         \
    }                                                                                              \
    var = std::move( unique_name.value )

/// \brief An "overloaded" macro that is replaced by VK_CHECK1
///        or VK_CHECK2 depending on the number of arguments.
#define VK_CHECK( ... )                                                                            \
    LTB_EXPAND( LTB_GET2( __VA_ARGS__, VK_CHECK2, VK_CHECK1, )(                                    \
        LTB_UNIQUE_NAME( vk_check_macro_result ),                                                  \
        __VA_ARGS__                                                                                \
    ) )
