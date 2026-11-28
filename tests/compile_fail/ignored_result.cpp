// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#include "ltb/utils/result.hpp"

// This file must NOT compile when warnings are errors: it ignores a `utils::Result`.
// The `IgnoredResultDoesNotCompile` test builds it and checks that the compiler refuses.
auto main( ) -> int
{
    ltb::utils::success( );
    return 0;
}
