// NOLINTBEGIN
// clang-format off

#include <catch2/catch_test_macros.hpp>
#include "../src/math/mathematics.h"
#include <limits>
#include <vector>

TEST_CASE("Top n cutoff", "[top-n-cutoff]")
    {
    SECTION("Last place")
        {
        CHECK(top_n_cutoff(std::vector<int>{ 1, 3, 5, 3, 3 }, 1) == 5);
        CHECK(top_n_cutoff(std::vector<int>{ 1, 3, 5, 3, 3 }, 3) == 3);
        CHECK(top_n_cutoff(std::vector<int>{ 1, 3, 5, 3, 3 }, 5) == 1);
        }
    SECTION("Ties for last place")
        {
        // the 3s are tied for second place
        CHECK(top_n_cutoff(std::vector<size_t>{ 1, 3, 5, 3, 3 }, 2) == 3);
        // everything ties
        CHECK(top_n_cutoff(std::vector<size_t>{ 7, 7, 7 }, 1) == 7);
        }
    SECTION("Fewer values than places")
        {
        // every value places, so the cutoff is the lowest value
        CHECK(top_n_cutoff(std::vector<int>{ 4, 2 }, 5) == 2);
        CHECK(top_n_cutoff(std::vector<int>{ -4, -2 }, 5) == -4);
        }
    SECTION("Negative values")
        {
        CHECK(top_n_cutoff(std::vector<int>{ -1, -8, -3, -5 }, 2) == -3);
        }
    SECTION("Floating point")
        {
        CHECK(top_n_cutoff(std::vector<double>{ 1.5, 9.25, 4.75 }, 2) == 4.75);
        }
    SECTION("Many values")
        {
        // 0-999, each appearing 10 times (interleaved, so not presorted)
        std::vector<size_t> values(10'000);
        for (size_t i = 0; i < values.size(); ++i)
            {
            values[i] = i % 1'000;
            }
        // the 999s are places 1-10
        CHECK(top_n_cutoff(values, 1) == 999);
        CHECK(top_n_cutoff(values, 5) == 999);
        CHECK(top_n_cutoff(values, 10) == 999);
        // the 998s are places 11-20
        CHECK(top_n_cutoff(values, 11) == 998);
        CHECK(top_n_cutoff(values, 20) == 998);
        // the 1s are places 9,981-9,990
        CHECK(top_n_cutoff(values, 9'990) == 1);
        // the 0s are places 9,991-10,000
        CHECK(top_n_cutoff(values, 9'991) == 0);
        // every value places, so this is the lowest value
        CHECK(top_n_cutoff(values, 10'000) == 0);
        }
    SECTION("Non-finite values are ignored")
        {
        constexpr double nan = std::numeric_limits<double>::quiet_NaN();
        constexpr double inf = std::numeric_limits<double>::infinity();
        CHECK(top_n_cutoff(std::vector<double>{ nan, 2.0, inf, 1.0 }, 1) == 2.0);
        CHECK_FALSE(top_n_cutoff(std::vector<double>{ nan, nan }, 1).has_value());
        }
    SECTION("No values or places")
        {
        CHECK_FALSE(top_n_cutoff(std::vector<int>{}, 3).has_value());
        // 0 place doesn't make sense
        CHECK_FALSE(top_n_cutoff(std::vector<int>{ 1, 2 }, 0).has_value());
        }
    }

// NOLINTEND
// clang-format on
