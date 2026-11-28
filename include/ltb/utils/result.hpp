// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/utils/error.hpp"
#include "ltb/utils/ignore.hpp"
#include "ltb/utils/macro.hpp"

// standard
#include <expected>
#include <functional>
#include <type_traits>
#include <utility>

// Macros to reduce typing when errors occur:

#define LTB_MAKE_UNEXPECTED_ERROR( ... ) ::std::unexpected( LTB_MAKE_ERROR( __VA_ARGS__ ) )
#define LTB_MAKE_UNEXPECTED_WARNING( ... ) ::std::unexpected( LTB_MAKE_WARNING( __VA_ARGS__ ) )

// Do not use this macro directly; use LTB_CHECK_VALID instead.
#define DETAIL_LTB_CHECK_VALID1( var )                                                             \
    do                                                                                             \
    {                                                                                              \
        if ( !( var ) )                                                                            \
        {                                                                                          \
            return LTB_MAKE_UNEXPECTED_ERROR( "{} invalid", #var );                                \
        }                                                                                          \
    } while ( false )

// Do not use this macro directly; use LTB_CHECK_VALID instead.
#define DETAIL_LTB_CHECK_VALID2( var, msg )                                                        \
    do                                                                                             \
    {                                                                                              \
        if ( !( var ) )                                                                            \
        {                                                                                          \
            return LTB_MAKE_UNEXPECTED_ERROR( "{} invalid: {}", #var, msg );                       \
        }                                                                                          \
    } while ( false )

/// \brief Checks if the inputs expression is valid,
///        otherwise returns an unexpected error.
#define LTB_CHECK_VALID( ... )                                                                     \
    LTB_EXPAND(                                                                                    \
        LTB_GET2( __VA_ARGS__, DETAIL_LTB_CHECK_VALID2, DETAIL_LTB_CHECK_VALID1, )( __VA_ARGS__ )  \
    )

// Do not use this macro directly; use LTB_CHECK_VALID_OR instead.
#define DETAIL_LTB_CHECK_VALID_OR1( var, callback )                                                \
    do                                                                                             \
    {                                                                                              \
        if ( !( var ) )                                                                            \
        {                                                                                          \
            return callback( LTB_MAKE_ERROR( "{} invalid", #var ) );                               \
        }                                                                                          \
    } while ( false )

// Do not use this macro directly; use LTB_CHECK_VALID_OR instead.
#define DETAIL_LTB_CHECK_VALID_OR2( var, msg, callback )                                           \
    do                                                                                             \
    {                                                                                              \
        if ( !( var ) )                                                                            \
        {                                                                                          \
            return callback( LTB_MAKE_ERROR( "{} invalid: {}", #var, msg ) );                      \
        }                                                                                          \
    } while ( false )

/// \brief Checks if the input expression is valid, otherwise returns
///        `callback( error )` from the enclosing function.
///
/// The callback's return type must match the enclosing function's (`void` is fine), e.g.
/// `LTB_CHECK_VALID_OR( ptr, log_error )` in a `void` function, or
/// `LTB_CHECK_VALID_OR( ptr, "need a pointer", []( auto const& ) { return -1; } )`.
#define LTB_CHECK_VALID_OR( ... )                                                                  \
    LTB_EXPAND( LTB_GET3( __VA_ARGS__, DETAIL_LTB_CHECK_VALID_OR2, DETAIL_LTB_CHECK_VALID_OR1, )(  \
        __VA_ARGS__                                                                                \
    ) )

// Do not use this macro directly; use LTB_CHECK instead.
#define DETAIL_LTB_CHECK1( unique_name, func )                                                     \
    do                                                                                             \
    {                                                                                              \
        if ( auto unique_name = to_void( func ); /* check for error -> */ !unique_name )           \
        {                                                                                          \
            return ::std::unexpected( unique_name.error( ) );                                      \
        }                                                                                          \
    } while ( false )

// Do not use this macro directly; use LTB_CHECK instead.
#define DETAIL_LTB_CHECK2( unique_name, var, func )                                                \
    auto&& unique_name = ( func );                                                                 \
    if ( !unique_name )                                                                            \
    {                                                                                              \
        return ::std::unexpected( unique_name.error( ) );                                          \
    }                                                                                              \
    var = std::move( *unique_name )

/// \brief An "overloaded" macro that is replaced by LTB_CHECK1
///        or LTB_CHECK2 depending on the number of arguments.
#define LTB_CHECK( ... )                                                                           \
    LTB_EXPAND( LTB_GET2( __VA_ARGS__, DETAIL_LTB_CHECK2, DETAIL_LTB_CHECK1, )(                    \
        LTB_UNIQUE_NAME( ltb_check_macro_result ),                                                 \
        __VA_ARGS__                                                                                \
    ) )

// Do not use this macro directly; use LTB_CHECK_OR instead.
#define DETAIL_LTB_CHECK_OR1( unique_name, func, callback )                                        \
    do                                                                                             \
    {                                                                                              \
        if ( auto unique_name = to_void( func ); /* check for error -> */ !unique_name )           \
        {                                                                                          \
            return callback( unique_name.error( ) );                                               \
        }                                                                                          \
    } while ( false )

// Do not use this macro directly; use LTB_CHECK_OR instead.
#define DETAIL_LTB_CHECK_OR2( unique_name, var, func, callback )                                   \
    auto&& unique_name = ( func );                                                                 \
    if ( !unique_name )                                                                            \
    {                                                                                              \
        return callback( unique_name.error( ) );                                                   \
    }                                                                                              \
    var = std::move( *unique_name )

/// \brief Like LTB_CHECK, but on error returns `callback( error )` from the enclosing
///        function instead of the error itself. Use it where the enclosing function
///        doesn't return a `Result` (e.g. log the error and return a default value).
///
///     LTB_CHECK_OR( func( ), callback );            // Ignores func's value.
///     LTB_CHECK_OR( auto value, func( ), callback ); // Declares `value` on success.
#define LTB_CHECK_OR( ... )                                                                        \
    LTB_EXPAND( LTB_GET3( __VA_ARGS__, DETAIL_LTB_CHECK_OR2, DETAIL_LTB_CHECK_OR1, )(              \
        LTB_UNIQUE_NAME( ltb_check_macro_result ),                                                 \
        __VA_ARGS__                                                                                \
    ) )

namespace ltb::utils
{

/// \brief A `std::expected` that has to be used: ignoring a returned `Result` is a compiler
///        warning, and an error when warnings are errors (`LTB_VLK_USE_STRICT_FLAGS`).
///
/// \code{.cpp}
///
/// // Returns an int or a `utils::Error`.
/// auto my_function( int non_negative ) -> utils::Result< int >
/// {
///     if ( non_negative < 0 )
///     {
///         return LTB_MAKE_UNEXPECTED_ERROR( "{} is negative", non_negative );
///     }
///     return non_negative;
/// }
///
/// auto caller( ) -> utils::Result< void >
/// {
///     my_function( 0 );                           // Doesn't compile: the result is ignored.
///
///     LTB_CHECK( my_function( 1 ) );              // Returns the error, if any.
///     LTB_CHECK( auto value, my_function( 2 ) );  // Same, and declares `value` on success.
///
///     if ( auto result = my_function( 3 ) )       // Handled by hand.
///     {
///         use( result.value( ) );
///     }
///
///     utils::ignore( my_function( 4 ) );          // Deliberately ignored.
///
///     return utils::success( );
/// }
///
/// \endcode
template < typename T = void, typename E = Error >
class [[nodiscard]] Result : public std::expected< T, E >
{
public:
    using std::expected< T, E >::expected;

    Result( ) = default;

    explicit( false ) Result( std::expected< T, E > const& other )
        : std::expected< T, E >( other )
    {
    }

    explicit( false ) Result( std::expected< T, E >&& other )
        : std::expected< T, E >( std::move( other ) )
    {
    }

    /// \brief Calls `next` with the value (or with nothing for a `Result< void >`) and
    ///        returns its `Result`. If this is an error, returns the error instead.
    /// \details Replaces `std::expected::and_then`, which only accepts functions that
    ///          return a `std::expected` itself.
    template < typename Self, typename Next >
    auto and_then( this Self&& self, Next&& next )
    {
        if constexpr ( std::is_void_v< T > )
        {
            using NextResult = std::remove_cvref_t< std::invoke_result_t< Next > >;
            if ( self.has_value( ) )
            {
                return NextResult{ std::invoke( std::forward< Next >( next ) ) };
            }
            return NextResult{ std::unexpect, std::forward< Self >( self ).error( ) };
        }
        else
        {
            using NextResult = std::remove_cvref_t<
                std::invoke_result_t< Next, decltype( *std::forward< Self >( self ) ) > >;
            if ( self.has_value( ) )
            {
                return NextResult{
                    std::invoke( std::forward< Next >( next ), *std::forward< Self >( self ) ),
                };
            }
            return NextResult{ std::unexpect, std::forward< Self >( self ).error( ) };
        }
    }
};

auto success( ) -> Result< void >;

/// \brief Drops a result's value, keeping only whether it succeeded.
template < typename T, typename E >
auto to_void( Result< T, E > const& result ) -> Result< void, E >
{
    if ( result.has_value( ) )
    {
        return { };
    }
    return std::unexpected( result.error( ) );
}

} // namespace ltb::utils
