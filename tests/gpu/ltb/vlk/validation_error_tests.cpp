// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////

// external
#include <gtest/gtest.h>
#include <spdlog/sinks/base_sink.h>
#include <spdlog/spdlog.h>

// standard
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

// Fails any test in this suite during which the Vulkan validation layer reports an error.
//
// `vlk::Instance` logs validation messages with spdlog, so they are collected by a log
// sink. They are checked when each test ends, which is after its fixture is destroyed, so
// errors from destroying objects in the wrong order are caught as well.
//
// Nothing is reported if the validation layer isn't enabled (release builds) or installed.
namespace ltb::vlk
{
namespace
{

constexpr auto validation_prefix = std::string_view{ "Validation Layer: " };

/// \brief Collects the validation errors that are logged.
class ValidationErrorSink : public spdlog::sinks::base_sink< std::mutex >
{
public:
    /// \brief Returns the errors logged since the last call, and forgets them.
    auto take_errors( ) -> std::vector< std::string >
    {
        auto const lock = std::lock_guard{ mutex_ };
        return std::exchange( errors_, { } );
    }

protected:
    auto sink_it_( spdlog::details::log_msg const& message ) -> void override
    {
        auto const text = std::string_view{ message.payload.data( ), message.payload.size( ) };
        if ( ( message.level >= spdlog::level::err ) && text.starts_with( validation_prefix ) )
        {
            errors_.emplace_back( text.substr( validation_prefix.size( ) ) );
        }
    }

    auto flush_( ) -> void override
    {
    }

private:
    std::vector< std::string > errors_ = { };
};

/// \brief Adds a failure to any test that logged validation errors.
class FailOnValidationErrors : public ::testing::EmptyTestEventListener
{
public:
    explicit FailOnValidationErrors( std::shared_ptr< ValidationErrorSink > sink )
        : sink_( std::move( sink ) )
    {
    }

    auto OnTestStart( ::testing::TestInfo const& ) -> void override
    {
        // Anything logged between tests doesn't belong to this one.
        auto const ignored = sink_->take_errors( );
    }

    auto OnTestEnd( ::testing::TestInfo const& ) -> void override
    {
        for ( auto const& error : sink_->take_errors( ) )
        {
            ADD_FAILURE( ) << "Vulkan validation error: " << error;
        }
    }

private:
    std::shared_ptr< ValidationErrorSink > sink_;
};

auto validation_error_sink( ) -> std::shared_ptr< ValidationErrorSink > const&
{
    static auto const sink = std::make_shared< ValidationErrorSink >( );
    return sink;
}

/// \brief Installs the sink and the listener before any test runs.
class ValidationErrorEnvironment : public ::testing::Environment
{
public:
    auto SetUp( ) -> void override
    {
        spdlog::default_logger( )->sinks( ).push_back( validation_error_sink( ) );

        // GoogleTest owns the listener.
        ::testing::UnitTest::GetInstance( )->listeners( ).Append(
            new FailOnValidationErrors{ validation_error_sink( ) }
        );
    }
};

// GoogleTest owns the environment. Registered here because the suite uses gtest_main.
[[maybe_unused]] auto* const validation_error_environment
    = ::testing::AddGlobalTestEnvironment( new ValidationErrorEnvironment{ } );

TEST( ValidationErrorTest, LoggedValidationErrorsAreCollected )
{
    spdlog::error( "{}something is wrong", validation_prefix );
    spdlog::error( "An unrelated error" );
    spdlog::warn( "{}only a warning", validation_prefix );

    // Taking the errors here also keeps them from failing this test.
    auto const errors = validation_error_sink( )->take_errors( );
    ASSERT_EQ( errors.size( ), 1U );
    EXPECT_EQ( errors.front( ), "something is wrong" );

    EXPECT_TRUE( validation_error_sink( )->take_errors( ).empty( ) );
}

} // namespace
} // namespace ltb::vlk
