// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// project
#include "ltb/utils/container_utils.hpp"
#include "ltb/utils/result.hpp"

// standard
#include <ranges>

namespace ltb::vlk
{

struct Get
{
    auto operator( )( auto const& object ) const
    {
        return object.get( );
    }

    auto operator( )( auto& object ) const
    {
        return object.get( );
    }
};

template < typename Object, typename Data >
auto get_member_functions(
    std::vector< Object > const&                objects,
    utils::MemberFunction< Data, Object > const member_function
) -> std::vector< std::decay_t< Data > >
{
    return objects
         | std::views::transform( utils::GetMemberFunction< Data, Object >{ member_function } )
         | std::ranges::to< std::vector >( );
}

template < typename Object, typename Data >
auto get_member_functions(
    std::vector< std::reference_wrapper< Object > > const& objects,
    utils::MemberFunction< Data, Object > const            member_function
) -> std::vector< std::decay_t< Data > >
{
    return objects
         | std::views::transform( utils::GetMemberFunction< Data, Object >{ member_function } )
         | std::ranges::to< std::vector >( );
}

} // namespace ltb::vlk
