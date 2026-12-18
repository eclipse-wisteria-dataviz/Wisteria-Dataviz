/** @addtogroup Utilities
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef WISTERIA_STATISTICS_H
#define WISTERIA_STATISTICS_H

#include "../debug/debug_assert.h"
#include "../util/frequencymap.h"
#include "mathematics.h"
#include "safe_math.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <numbers>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

/// @brief Namespace for statistics classes.
namespace statistics
    {
    /** @returns The valid (non-NaN) number of observations from the specified range.
        @param data The data to analyze.*/
    [[nodiscard]]
    inline size_t valid_n(const std::vector<double>& data) noexcept
        {
        return std::count_if(data.cbegin(), data.cend(),
                             [](double val) noexcept { return std::isfinite(val); });
        }

    /** @brief Calculates the mode(s) (most repeated value) from a specified range.
        @param data The data to analyze.
        @returns A set containing all modes from a specified range.\n
            In the case of a tie, multiple modes will be returned.
        @warning If analyzing floating-point data, NaN should be removed prior to calling this.*/
    template<typename T>
    [[nodiscard]]
    std::set<T> mode(const std::vector<T>& data)
        {
        std::set<T> modes;
        if (data.empty())
            {
            return modes;
            }
        frequency_set<T> groups;
        // this will sort the larger items to the front
        std::multimap<size_t, T, std::greater<size_t>> groupsByCount;
        // look at the full range of the data, not just non-NaN
        for (const auto& val : data)
            {
            groups.insert(val);
            }
        // flip the groupings so that the size of each group is the first element
        for (auto pos = groups.get_data().cbegin(); pos != groups.get_data().cend(); ++pos)
            {
            groupsByCount.emplace(pos->second, pos->first);
            }
        // start at the most frequent group and work forwards to get any other modes
        // that have the same count
        if (groupsByCount.size())
            {
            const size_t modeGroupSize = groupsByCount.cbegin()->first;
            for (auto groupsIter = groupsByCount.cbegin(); groupsIter != groupsByCount.cend();
                 ++groupsIter)
                {
                if (groupsIter->first == modeGroupSize)
                    {
                    modes.insert(groupsIter->second);
                    }
                else
                    {
                    break;
                    }
                }
            }

        return modes;
        }

    /** @brief Calculates the mode(s) (most repeated value) from a specified range.
        @param data The data to analyze.
        @param transformValue Function to transform values when grouping them.\n
            For example, you can pass in a functor to round double values into integers.
        @returns A set containing all modes from a specified range.\n
            In the case of a tie, multiple modes will be returned.
        @warning If analyzing floating-point data, NaN should be removed prior to calling this.*/
    template<typename T, typename predicateT>
    [[nodiscard]]
    std::set<T> mode(const std::vector<T>& data, predicateT transformValue)
        {
        std::set<T> modes;
        if (data.empty())
            {
            return modes;
            }
        frequency_set<T> groups;
        // this will sort the larger items to the front
        std::multimap<size_t, T, std::greater<size_t>> groupsByCount;
        // look at the full range of the data, not just non-NaN
        for (const auto& val : data)
            {
            groups.insert(transformValue(val));
            }
        // flip the groupings so that the size of each group is the first element
        for (auto pos = groups.get_data().cbegin(); pos != groups.get_data().cend(); ++pos)
            {
            groupsByCount.emplace(pos->second, pos->first);
            }
        // start at the most frequent group and work forwards to get any other modes
        // that have the same count
        if (groupsByCount.size())
            {
            const size_t modeGroupSize = groupsByCount.cbegin()->first;
            for (auto groupsIter = groupsByCount.cbegin(); groupsIter != groupsByCount.cend();
                 ++groupsIter)
                {
                if (groupsIter->first == modeGroupSize)
                    {
                    modes.insert(groupsIter->second);
                    }
                else
                    {
                    break;
                    }
                }
            }

        return modes;
        }

    /** @returns The means (average) value from the specified range.
        @param data The data to analyze.
        @throws std::invalid_argument If no observations are provided, throws an exception.*/
    [[nodiscard]]
    inline double mean(const std::vector<double>& data)
        {
        const auto N = valid_n(data);
        const double summation = std::accumulate(
            data.cbegin(), data.cend(), 0.0, [](const double initVal, const double val) noexcept
            { return initVal + (!std::isfinite(val) ? 0.0 : val); });
        if (N == 0)
            {
            throw std::invalid_argument("No observations in mean calculation.");
            }
        if (summation == 0.0)
            {
            return 0.0;
            }
        return safe_divide<double>(summation, static_cast<double>(N));
        }

    /** @returns The median value from the specified range (assumes data is already sorted).
        @param begin The start of the data range.
        @param end The end of the data range.
        @warning NaN values should be removed from the input prior to calling this.
        @throws std::invalid_argument If no observations are provided, throws an exception.*/
    [[nodiscard]]
    inline double median_presorted(const std::vector<double>::const_iterator& begin,
                                   const std::vector<double>::const_iterator& end)
        {
        // since we are looking at specific positions in the data,
        // we have to look at the whole range of the data, not just
        // the non-NaN values
        const size_t sizeN = std::distance(begin, end);
        if (sizeN == 1)
            {
            return *begin;
            }
        if (sizeN == 0)
            {
            throw std::invalid_argument("No observations in median calculation.");
            }
        const size_t lowerMidPoint = (sizeN / 2) - 1; // subtract 1 because of 0-based indexing
        if (is_even(sizeN))
            {
            return (*(begin + lowerMidPoint) + *(begin + lowerMidPoint + 1)) /
                   static_cast<double>(2);
            }
        return *(begin + lowerMidPoint + 1);
        }

    /** @returns The median value from the specified range (assumes data is already sorted).
        @param data The data to analyze.
        @warning NaN values should be removed from the input prior to calling this.*/
    [[nodiscard]]
    inline double median_presorted(const std::vector<double>& data)
        {
        return median_presorted(data.cbegin(), data.cend());
        }

    /** @returns The median value from the specified range.
        @param data The data to analyze.*/
    [[nodiscard]]
    inline double median(const std::vector<double>& data)
        {
        std::vector<double> dest;
        dest.reserve(data.size());
        // don't copy NaN into buffer
        std::ranges::copy_if(data, std::back_inserter(dest),
                             [](const auto val) noexcept { return std::isfinite(val); });
        std::ranges::sort(dest);
        return median_presorted(dest);
        }

    /** @returns The sum of squares/cubes/etc. from the specified range.
        @param data The data to analyze.
        @param power The exponent value (e.g., 2 will give you the sum of squares).*/
    [[nodiscard]]
    inline double sum_of_powers(const std::vector<double>& data, const double power)
        {
        const double mean_val = mean(data);

        return std::accumulate(
            data.cbegin(), data.cend(), 0.0,
            [mean_val, power](const double lhs, const double rhs)
            {
                return lhs +
                       // ignore NaN
                       (!std::isfinite(rhs) ? 0.0 :
                                              std::pow(static_cast<double>(rhs - mean_val), power));
            });
        }

    /** @returns The variance from the specified range.
        @param data The data to analyze.
        @param is_sample Set to @c true to use sample variance (i.e., N-1).
        @throws std::invalid_argument If less than two observations are provided,
            throws an exception.*/
    [[nodiscard]]
    inline double variance(const std::vector<double>& data, const bool is_sample)
        {
        // sum of squares/N-1
        const double sos = sum_of_powers(data, 2);
        const size_t N = valid_n(data);
        if (N < 2)
            {
            throw std::invalid_argument("Not enough observations to calculate variance.");
            }
        if (sos == 0.0)
            {
            return 0.0;
            }
        return safe_divide<double>(sos, static_cast<double>(is_sample ? (N - 1) : N));
        }

    /** @returns The standard deviation from the specified range.
        @param data The data to analyze.
        @param is_sample Set to @c true to use sample variance (i.e., N-1).
        @throws std::invalid_argument If less than two observations are provided,
            throws an exception.*/
    [[nodiscard]]
    inline double standard_deviation(const std::vector<double>& data, const bool is_sample)
        {
        if (data.size() < 2)
            {
            throw std::invalid_argument("Not enough observations to calculate std. dev.");
            }
        // square root of variance
        return std::sqrt(variance(data, is_sample));
        }

    /** @returns A value, converted to a z-score.
        @param value The value to convert.
        @param mean The sample mean.
        @param stdDev The sample standard deviation.*/
    [[nodiscard]]
    inline double z_score(const double value, const double mean, const double stdDev) noexcept
        {
        return safe_divide<double>(value - mean, stdDev);
        }

    /** @returns The standard error of the mean from the specified range.
            The standard deviation of all sample mean estimates of a population mean.
            For example, if multiple samples of size N are taken from a population,
            the means will more than likely vary between samplings.
            The standard error will measure the standard deviation of these sample means.
        @param data The data to analyze.
        @param is_sample Set to @c true to use sample variance (i.e., N-1).
        @throws std::invalid_argument If less than two observations are provided,
            throws an exception.*/
    [[nodiscard]]
    inline double standard_error_of_mean(const std::vector<double>& data, const bool is_sample)
        {
        const auto N = valid_n(data);
        if (N < 2)
            {
            throw std::invalid_argument("Not enough observations to calculate SEM.");
            }
        return safe_divide<double>(standard_deviation(data, is_sample),
                                   std::sqrt(static_cast<double>(N)));
        }

    /** @brief Gets the skewness from the specified range.
        @details Skewness measures the asymmetry of the probability distribution.
            A zero skew indicates a symmetrical balance in the distribution.
            A negative skew indicates that the left side of the distribution is longer and most
            of the values are concentrated on the right.
            A positive skew indicates that the right side of the distribution is longer and most
            of the values are concentrated on the left.
        @param data The data to analyze.
        @param is_sample Set to @c true to use sample variance (i.e., N-1).
        @returns The skewness from the specified range.
        @throws std::invalid_argument If less than three observations are provided,
            throws an exception.*/
    [[nodiscard]]
    inline double skewness(const std::vector<double>& data, const bool is_sample)
        {
        const auto N = valid_n(data);
        if (N < 3)
            {
            throw std::invalid_argument("Not enough observations to calculate Skewness.");
            }

        return safe_divide<double>(N * sum_of_powers(data, 3),
                                   (N - 1) * (N - 2) *
                                       std::pow(standard_deviation(data, is_sample), 3));
        }

    /** @brief Gets the Kurtosis from the specified range.
        @details Kurtosis measures the peakedness of a distribution. Zero indicates a normal
            distribution, a positive value represents a sharp curve, and a negative value
            represents a flat distribution.
        @param data The data to analyze.
        @param is_sample Set to @c true to use sample variance (i.e., N-1).
        @returns The Kurtosis from the specified range.
        @throws std::invalid_argument If less than four observations are provided,
            throws an exception.*/
    [[nodiscard]]
    inline double kurtosis(const std::vector<double>& data, const bool is_sample)
        {
        const auto N = valid_n(data);
        if (N < 4)
            {
            throw std::invalid_argument("Not enough observations to calculate Kurtosis.");
            }

        return safe_divide<double>(
            N * (N + 1) * sum_of_powers(data, 4) -
                3 * sum_of_powers(data, 2) * sum_of_powers(data, 2) * (N - 1),
            (N - 1) * (N - 2) * (N - 3) * std::pow(standard_deviation(data, is_sample), 4));
        }

    /** @brief Calculates the 25th and 75th percentiles from the specified range using the
            Tukey hinges method. Median is taken from lower and upper halves if N is even.
            If N is odd, then overall median is included in both the lower and upper half and
            median is taken from those halves. This is that method that R appears to do.
        @param data The data to analyze.
        @param[out] lower_quartile_value The calculated lower quartile.
        @param[out] upper_quartile_value The calculated upper quartile.
        @note Data must be sorted beforehand.
        @throws std::invalid_argument If no observations are provided, throws an exception.*/
    inline void quartiles_presorted(const std::vector<double>& data, double& lower_quartile_value,
                                    double& upper_quartile_value)
        {
        const size_t N = data.size();
        if (N == 0)
            {
            throw std::invalid_argument("No observations in quartiles calculation.");
            }

        const auto middlePosition =
            static_cast<size_t>(std::ceil(safe_divide<double>(static_cast<double>(N), 2.0)));
        // make sure we are splitting data into even halves
        assert(std::distance(data.cbegin(), data.cbegin() + middlePosition) ==
               std::distance(data.cbegin() + middlePosition - (is_even(N) ? 0 : 1), data.cend()));
        // lower half (will include the median point if N is odd)
        lower_quartile_value = median_presorted(data.cbegin(), data.cbegin() + middlePosition);
        // upper half (will step back to include median point if N is odd)
        upper_quartile_value =
            median_presorted(data.cbegin() + middlePosition - (is_even(N) ? 0 : 1), data.cend());
        }

    /** @brief Calculates the outlier and extreme ranges for a given range.
        @param LBV The lower boundary.
        @param UBV The upper boundary.
        @param[out] lower_outlier_boundary The lower outlier boundary.
        @param[out] upper_outlier_boundary The upper outlier boundary.
        @param[out] lower_extreme_boundary The lower extreme boundary.
        @param[out] upper_extreme_boundary The upper extreme boundary.*/
    template<typename T>
    inline void outlier_extreme_ranges(double LBV, double UBV, double& lower_outlier_boundary,
                                       double& upper_outlier_boundary,
                                       double& lower_extreme_boundary,
                                       double& upper_extreme_boundary) noexcept
        {
        constexpr double OUTLIER_COEFFICIENT = 1.5;
        lower_outlier_boundary = LBV - OUTLIER_COEFFICIENT * (UBV - LBV);
        upper_outlier_boundary = UBV + OUTLIER_COEFFICIENT * (UBV - LBV);
        lower_extreme_boundary = LBV - 2 * OUTLIER_COEFFICIENT * (UBV - LBV);
        upper_extreme_boundary = UBV + 2 * OUTLIER_COEFFICIENT * (UBV - LBV);
        }

    /** @brief Accepts a range of data and iteratively returns the outliers.
        @details You can get the outlier and extreme ranges from the data, as
         well as read the outlier values one-by-one.
        @code
         // analyze a data series and retrieve its outliers
         std::vector<double> values = { 5, 9, -3, 6, 7, 6, 6, 4, 3, 17 };
         // load the data
         statistics::find_outliers
            findOutlier(values);
         std::vector<int> theOutliers;
         // iterate through the outliers by calling operator().
         for (;;)
            {
            auto nextOutlier = findOutlier();
            if (nextOutlier == values.cend())
                { break; }
            theOutliers.push_back(*nextOutlier);
            }
         // theOutliers will now be filled with -3 and 17
        @endcode
       */
    class find_outliers
        {
      public:
        /** @brief Constructor that accepts data and analyzes it.
            @param data The data to analyze.*/
        explicit find_outliers(const std::vector<double>& data)
            : m_current_position(data.cbegin()), m_end(data.cend())
            {
            set_data(data);
            }

        /** @brief Sets the data and analyzes it.
            @param data The data to analyze.*/
        void set_data(const std::vector<double>& data)
            {
            // reset
            double lq{ std::numeric_limits<double>::quiet_NaN() },
                uq{ std::numeric_limits<double>::quiet_NaN() };
            lo = uo = le = ue = std::numeric_limits<double>::quiet_NaN();
            m_current_position = data.cbegin();
            m_end = data.cend();
            m_temp_buffer.clear();
            m_temp_buffer.reserve(data.size());
            // don't copy NaN into buffer
            std::ranges::copy_if(data, std::back_inserter(m_temp_buffer),
                                 [](const auto val) noexcept { return std::isfinite(val); });
            // if no valid data, then leave boundaries as NaN and bail
            if (m_temp_buffer.empty())
                {
                return;
                }
            std::ranges::sort(m_temp_buffer);
            // calculate the quartile ranges
            statistics::quartiles_presorted(m_temp_buffer, lq, uq);
            // calculate the outliers and extremes
            statistics::outlier_extreme_ranges<double>(lq, uq, lo, uo, le, ue);
            }

        /// @returns A pointer/iterator to the next outlier,
        ///     or end of the container if no more outliers.
        [[nodiscard]]
        std::vector<double>::const_iterator operator()() noexcept
            {
            m_current_position = std::find_if(
                m_current_position, m_end, [this](const auto& val) noexcept
                { return std::isfinite(val) && !is_within<double>(std::make_pair(lo, uo), val); });
            return (m_end == m_current_position) ? m_end : m_current_position++;
            }

        /// @returns The lower outlier boundary, or NaN if data are empty.
        [[nodiscard]]
        double get_lower_outlier_boundary() const noexcept
            {
            return lo;
            }

        /// @returns The upper outlier boundary, or NaN if data are empty.
        [[nodiscard]]
        double get_upper_outlier_boundary() const noexcept
            {
            return uo;
            }

        /// @returns The lower extreme boundary, or NaN if data are empty.
        [[nodiscard]]
        double get_lower_extreme_boundary() const noexcept
            {
            return le;
            }

        /// @returns The upper extreme boundary, or NaN if data are empty.
        [[nodiscard]]
        double get_upper_extreme_boundary() const noexcept
            {
            return ue;
            }

      private:
        std::vector<double>::const_iterator m_current_position;
        std::vector<double>::const_iterator m_end;
        std::vector<double> m_temp_buffer;
        double lo{ std::numeric_limits<double>::quiet_NaN() };
        double uo{ std::numeric_limits<double>::quiet_NaN() };
        double le{ std::numeric_limits<double>::quiet_NaN() };
        double ue{ std::numeric_limits<double>::quiet_NaN() };
        };

    /** @returns The normalized (i.e., within the 0-1 range) value for a number compared
            to the specified range.
        @param range_min The start of the range to normalize the value to.
        @param range_max The end of the range to normalize the value to.
        @param value The value to normalize.
        @note If the provided range is zero and the value is at that same value, then
            zero will be returned (the high and low are the same here, so zero is used).
        @throws std::invalid_argument If max is higher than min, throws an exception.*/
    template<typename T>
    [[nodiscard]]
    inline double normalize(const T range_min, const T range_max, T value)
        {
        if (std::is_floating_point_v<T> &&
            (!std::isfinite(range_min) || !std::isfinite(range_max) || !std::isfinite(value)))
            {
            return value;
            }
        NON_UNIT_TEST_ASSERT(range_max >= range_min);
        NON_UNIT_TEST_ASSERT(is_within(value, range_min, range_max));
        if (range_max < range_min || !is_within(value, range_min, range_max))
            {
            throw std::invalid_argument("Invalid value or range used in call to normalize.");
            }
        const double range = range_max - range_min;
        return safe_divide<double>(value - range_min, range);
        }

    /** @brief Calculates the phi coefficient (contingency coefficient) between two binary arrays.
        @param begin1 The start of the first range.
        @param end1 The end of the first range.
        @param begin2 The start of the second range.
        @param end2 The end of the second range.
        @returns The phi coefficient.*/
    template<typename T>
    [[nodiscard]]
    inline double phi_coefficient(const T begin1, const T end1, const T begin2, const T end2)
        {
        NON_UNIT_TEST_ASSERT((end1 - begin1) == (end2 - begin2) &&
                             "Arrays passed to phi_coefficient must be the same size!");
        if ((end1 - begin1) != (end2 - begin2))
            {
            throw std::range_error("Arrays passed to phi_coefficient must be the same size!");
            }
        long long n11(0), n10(0), n01(0), n00(0);
        for (ptrdiff_t i = 0; i < end1 - begin1; ++i)
            {
            (begin1[i] > 0 && begin2[i] > 0)   ? ++n11 :
            (begin1[i] > 0 && begin2[i] == 0)  ? ++n10 :
            (begin1[i] == 0 && begin2[i] > 0)  ? ++n01 :
            (begin1[i] == 0 && begin2[i] == 0) ? ++n00 :
                                                 0;
            }
        const long long n_dot_1 = n11 + n01;
        const long long n_dot_0 = n10 + n00;
        const long long n1_dot = n11 + n10;
        const long long n0_dot = n01 + n00;
        [[maybe_unused]]
        const long long n = n1_dot + n0_dot;
        const auto pc = safe_divide<double>((n11 * n00) - (n10 * n01),
                                            std::sqrt(n1_dot * n0_dot * n_dot_0 * n_dot_1));
        assert(is_within<double>(pc, -1, 1) &&
               "Error in phi coefficient calculation. Value should be -1 >= and <= 1.");
        return pc;
        }

    /** @brief Results from a simple linear regression analysis.
        @details Contains slope, intercept, R-squared, correlation coefficient,
            standard errors, t-statistic, and p-value for the slope.
        @par Citations:
            Kutner, Michael H., et al. *Applied Linear Statistical Models*. 5th ed.,
            McGraw-Hill/Irwin, 2004.*/
    struct linear_regression_results
        {
        /// @brief slope of the regression line (beta_1).
        double slope{ std::numeric_limits<double>::quiet_NaN() };
        /// @brief y-intercept of the regression line (beta_0).
        double intercept{ std::numeric_limits<double>::quiet_NaN() };
        /// @brief coefficient of determination (proportion of variance explained).
        double r_squared{ std::numeric_limits<double>::quiet_NaN() };
        /// @brief Pearson correlation coefficient.
        double correlation{ std::numeric_limits<double>::quiet_NaN() };
        /// @brief standard error of the estimate (residual standard error).
        double standard_error{ std::numeric_limits<double>::quiet_NaN() };
        /// @brief standard error of the slope coefficient.
        double slope_standard_error{ std::numeric_limits<double>::quiet_NaN() };
        /// @brief t-statistic for testing H0: slope = 0.
        double t_statistic{ std::numeric_limits<double>::quiet_NaN() };
        /// @brief two-tailed p-value for the slope coefficient.
        double p_value{ std::numeric_limits<double>::quiet_NaN() };
        /// @brief number of valid observation pairs used.
        size_t n{ 0 };
        /// @brief mean of x values (used for confidence interval calculations).
        double mean_x{ std::numeric_limits<double>::quiet_NaN() };
        /// @brief sum of squared deviations of x (used for confidence interval calculations).
        double ss_xx{ std::numeric_limits<double>::quiet_NaN() };

        /// @returns @c true if the regression was successfully computed.
        [[nodiscard]]
        bool is_valid() const noexcept
            {
            return n >= 2 && std::isfinite(slope) && std::isfinite(intercept);
            }
        };

    /** @brief Computes the regularized incomplete beta function I_x(a, b).
        @param x The evaluation point (0 <= x <= 1).
        @param shape1 First shape parameter.
        @param shape2 Second shape parameter.
        @returns The regularized value (normalized to the range [0, 1]).\n
            If @p shape1 or @p shape2 is not positive, any argument is NaN or infinite,
            or the calculation does not converge, returns NaN.
        @par Citations:
            Abramowitz, Milton, and Irene A. Stegun.
            *Handbook of Mathematical Functions with Formulas, Graphs, and Mathematical Tables*.
            9th printing, Dover Publications, 1965, formula 26.5.8.

            Lentz, William J.
            "Generating Bessel Functions in Mie Scattering Calculations Using Continued Fractions."
            *Applied Optics*, vol. 15, no. 3, 1976, pp. 668-71.*/
    [[nodiscard]]
    inline double regularized_incomplete_beta(double x, double shape1, double shape2)
        {
        if (!std::isfinite(x) || !std::isfinite(shape1) || !std::isfinite(shape2) || shape1 <= 0 ||
            shape2 <= 0)
            {
            return std::numeric_limits<double>::quiet_NaN();
            }
        if (x <= 0.0)
            {
            return 0.0;
            }
        if (x >= 1.0)
            {
            return 1.0;
            }

        // use symmetry relation for numerical stability when x > (a+1)/(a+b+2)
        const bool symmetry = x > safe_divide<double>(shape1 + 1.0, shape1 + shape2 + 2.0);
        if (symmetry)
            {
            x = 1.0 - x;
            std::swap(shape1, shape2);
            }

        // compute log of the beta function coefficient
        // ln(x^a * (1-x)^b / B(a,b)) where B(a,b) = Gamma(a)*Gamma(b)/Gamma(a+b)
        const double logBetaCoeff = shape1 * std::log(x) + shape2 * std::log(1.0 - x) +
                                    std::lgamma(shape1 + shape2) - std::lgamma(shape1) -
                                    std::lgamma(shape2);
        const double betaCoeff = std::exp(logBetaCoeff);

        constexpr double TINY{ 1e-30 };
        constexpr double EPS{ 1e-15 };
        constexpr double MIN_ITER{ 1'000 };
        constexpr double MAX_ITER{ 10'000'000 };

        // near the symmetry switch, the terms needed grow with sqrt(max(a, b))
        const auto maxIterations{ static_cast<size_t>(
            std::clamp(20 * std::sqrt(std::max(shape1, shape2)), MIN_ITER, MAX_ITER)) };

        // numerators of 1/(1 + d_1/(1 + d_2/(1 + ...))), with a leading numerator of 1
        const auto fractionNumerator = [shape1, shape2, x](const size_t term)
        {
            if (term == 0)
                {
                return 1.0;
                }
            const auto half{ static_cast<double>(term / 2) };
            if (term % 2 == 0)
                {
                // d_{2m}
                return safe_divide<double>(half * (shape2 - half) * x,
                                           (shape1 + 2.0 * half - 1.0) * (shape1 + 2.0 * half));
                }
            // d_{2m+1}
            return safe_divide<double>(-(shape1 + half) * (shape1 + shape2 + half) * x,
                                       (shape1 + 2.0 * half) * (shape1 + 2.0 * half + 1.0));
        };

        // modified Lentz's method
        double result{ TINY };
        double lentzC{ result };
        double lentzD{ 0.0 };
        bool hasConverged{ false };
        for (size_t term = 0; term < maxIterations; ++term)
            {
            const double numerator{ fractionNumerator(term) };
            lentzD = 1.0 + numerator * lentzD;
            if (std::abs(lentzD) < TINY)
                {
                lentzD = TINY;
                }
            lentzC = 1.0 + safe_divide<double>(numerator, lentzC);
            if (std::abs(lentzC) < TINY)
                {
                lentzC = TINY;
                }
            lentzD = safe_divide<double>(1.0, lentzD);
            const double delta{ lentzC * lentzD };
            result *= delta;
            if (std::abs(delta - 1.0) < EPS)
                {
                hasConverged = true;
                break;
                }
            }

        if (!hasConverged)
            {
            return std::numeric_limits<double>::quiet_NaN();
            }
        const double value{ std::clamp(safe_divide<double>(betaCoeff * result, shape1), 0.0, 1.0) };
        return symmetry ? 1.0 - value : value;
        }

    /** @brief Calculates the two-tailed p-value from a t-distribution.
        @details Uses the relationship between the t-distribution CDF and the
            regularized incomplete beta function:
            P(T <= t) = 1 - 0.5 * I_{df/(df+t^2)}(df/2, 0.5) for t > 0.
        @param t The t-statistic.
        @param df The degrees of freedom (must be positive).
        @returns The two-tailed p-value, or NaN if @p df is not positive,
            either argument is NaN or infinite, or the calculation does not converge.
        @par Citations:
            Abramowitz, Milton, and Irene A. Stegun.
            *Handbook of Mathematical Functions with Formulas, Graphs, and Mathematical Tables*.
            9th printing, Dover Publications, 1965.*/
    [[nodiscard]]
    inline double t_distribution_p_value(double t, double df)
        {
        if (df <= 0.0 || !std::isfinite(t) || !std::isfinite(df))
            {
            return std::numeric_limits<double>::quiet_NaN();
            }

        // compute one-tailed probability using incomplete beta function
        const auto x = safe_divide<double>(df, df + (t * t));
        const double oneTailed = 0.5 * regularized_incomplete_beta(x, df * 0.5, 0.5);

        // return two-tailed p-value
        return 2.0 * oneTailed;
        }

    /** @brief Computes the regularized upper incomplete gamma function Q(a, x).
        @param shape The shape parameter (a), which must be positive.
        @param value The evaluation point (x), which must be non-negative.
        @returns The regularized value (in the range [0, 1]).\n
            If @p shape is not positive or is infinite, @p value is negative, either is NaN,
            or the calculation does not converge, returns NaN.
        @par Citations:
            Abramowitz, Milton, and Irene A. Stegun.
            *Handbook of Mathematical Functions with Formulas, Graphs, and Mathematical Tables*.
            9th printing, Dover Publications, 1965, formulas 6.5.29 and 6.5.31.

            Lentz, William J.
            "Generating Bessel Functions in Mie Scattering Calculations Using Continued Fractions."
            *Applied Optics*, vol. 15, no. 3, 1976, pp. 668-71.*/
    [[nodiscard]]
    inline double regularized_upper_incomplete_gamma(const double shape, const double value)
        {
        if (!std::isfinite(shape) || std::isnan(value) || shape <= 0 || value < 0)
            {
            return std::numeric_limits<double>::quiet_NaN();
            }
        if (value == 0.0)
            {
            return 1.0;
            }
        if (!std::isfinite(value))
            {
            return 0.0;
            }

        constexpr double TINY{ 1e-300 };
        constexpr double EPS{ 1e-15 };
        constexpr double MIN_ITER{ 1'000 };
        constexpr double MAX_ITER{ 10'000'000 };

        // near x = a, both methods need about 8 * sqrt(a) iterations to converge
        const auto maxIterations{ static_cast<size_t>(
            std::clamp(20 * std::sqrt(shape), MIN_ITER, MAX_ITER)) };

        if (value < shape + 1.0)
            {
            // P(a, x) = x^a * e^-x / Gamma(a + 1) * sum(x^n / ((a + 1)(a + 2)...(a + n))),
            // then Q = 1 - P
            const double logSeriesCoeff{ shape * std::log(value) - value -
                                         std::lgamma(shape + 1.0) };
            double term{ 1.0 };
            double sum{ 1.0 };
            bool hasConverged{ false };
            for (size_t i = 1; i <= maxIterations; ++i)
                {
                term *= safe_divide<double>(value, shape + static_cast<double>(i));
                sum += term;
                if (std::abs(term) < std::abs(sum) * EPS)
                    {
                    hasConverged = true;
                    break;
                    }
                }
            return hasConverged ? std::clamp(1.0 - (sum * std::exp(logSeriesCoeff)), 0.0, 1.0) :
                                  std::numeric_limits<double>::quiet_NaN();
            }

        // ln(x^a * e^-x / Gamma(a))
        const double logCoeff{ shape * std::log(value) - value - std::lgamma(shape) };

        // continued fraction for Q(a, x), using Lentz's algorithm
        double fractionB{ value + 1.0 - shape };
        double fractionC{ 1.0 / TINY };
        double fractionD{ safe_divide<double>(1.0, fractionB) };
        double result{ fractionD };
        bool hasConverged{ false };
        for (size_t i = 1; i <= maxIterations; ++i)
            {
            const auto iDouble{ static_cast<double>(i) };
            const double fractionA{ -iDouble * (iDouble - shape) };
            fractionB += 2.0;
            fractionD = fractionA * fractionD + fractionB;
            if (std::abs(fractionD) < TINY)
                {
                fractionD = TINY;
                }
            fractionC = fractionB + safe_divide<double>(fractionA, fractionC);
            if (std::abs(fractionC) < TINY)
                {
                fractionC = TINY;
                }
            fractionD = safe_divide<double>(1.0, fractionD);
            const double delta{ fractionD * fractionC };
            result *= delta;
            if (std::abs(delta - 1.0) < EPS)
                {
                hasConverged = true;
                break;
                }
            }
        return hasConverged ? std::clamp(std::exp(logCoeff) * result, 0.0, 1.0) :
                              std::numeric_limits<double>::quiet_NaN();
        }

    /** @brief Calculates the p-value (upper tail) of a chi-square statistic.
        @details Uses the relationship between the chi-square distribution and the
            regularized upper incomplete gamma function: P(X >= x) = Q(df/2, x/2).
        @param chiSquare The chi-square statistic.
        @param df The degrees of freedom (must be positive).
        @returns The p-value, or NaN if @p df is not positive or is not finite,
            @p chiSquare is negative or NaN, or the calculation does not converge.
        @par Citations:
            Abramowitz, Milton, and Irene A. Stegun.
            *Handbook of Mathematical Functions with Formulas, Graphs, and Mathematical Tables*.
            9th printing, Dover Publications, 1965.*/
    [[nodiscard]]
    inline double chi_square_p_value(const double chiSquare, const double df)
        {
        if (!std::isfinite(df) || df <= 0.0 || std::isnan(chiSquare) || chiSquare < 0.0)
            {
            return std::numeric_limits<double>::quiet_NaN();
            }
        return regularized_upper_incomplete_gamma(df * 0.5, chiSquare * 0.5);
        }

    /** @returns The stars that mark how significant a p-value is:
            - @c "***" if below 0.001
            - @c "**" if below 0.01
            - @c "*" if below 0.05
            - or empty if not significant (or NaN)
        @param pValue The p-value.*/
    [[nodiscard]]
    inline std::wstring significance_stars(const double pValue)
        {
        if (pValue < 0.001)
            {
            return L"***";
            }
        if (pValue < 0.01)
            {
            return L"**";
            }
        if (pValue < 0.05)
            {
            return L"*";
            }
        return {};
        }

    /** @returns The stars that mark how significant a z-score is (two-sided),
            using the same levels as significance_stars().\n
            For example, @c "*" if beyond ~±1.96 and @c "***" if beyond ~±3.29.
        @param zScore The z-score (e.g., an adjusted residual).
        @sa https://en.wikipedia.org/wiki/Normal_distribution#Standard_deviation_and_coverage*/
    [[nodiscard]]
    inline std::wstring z_score_significance_stars(const double zScore)
        {
        // two-sided p-value from the standard normal distribution
        return significance_stars(std::erfc(std::abs(zScore) / std::numbers::sqrt2));
        }

    /** @brief Calculates the expected counts of a contingency table if its rows and
            columns are independent.
        @param table The observed counts, indexed by row and then column.
        @returns Each cell's row total times its column total, divided by the grand total.\n
            Empty if the table has:
            - fewer than two rows or columns
            - rows of different lengths
            - negative or non-finite counts
            - or a row or column of zeros
        @par Citations:
            Agresti, Alan. *Categorical Data Analysis*. 3rd ed., Wiley, 2013.*/
    [[nodiscard]]
    inline std::vector<std::vector<double>>
    expected_counts(const std::vector<std::vector<double>>& table)
        {
        if (table.size() < 2 || table.front().size() < 2)
            {
            return {};
            }
        const size_t columnCount{ table.front().size() };
        std::vector<double> rowTotals(table.size(), 0.0);
        std::vector<double> columnTotals(columnCount, 0.0);
        double grandTotal{ 0 };
        for (size_t row = 0; row < table.size(); ++row)
            {
            if (table[row].size() != columnCount)
                {
                return {};
                }
            for (size_t col = 0; col < columnCount; ++col)
                {
                const double count{ table[row][col] };
                if (!std::isfinite(count) || count < 0)
                    {
                    return {};
                    }
                rowTotals[row] += count;
                columnTotals[col] += count;
                grandTotal += count;
                }
            }
        const auto isEmpty = [](const double total) { return total <= 0; };
        if (!std::isfinite(grandTotal) || std::ranges::any_of(rowTotals, isEmpty) ||
            std::ranges::any_of(columnTotals, isEmpty))
            {
            return {};
            }

        std::vector<std::vector<double>> expected(table.size(),
                                                  std::vector<double>(columnCount, 0.0));
        for (size_t row = 0; row < table.size(); ++row)
            {
            for (size_t col = 0; col < columnCount; ++col)
                {
                expected[row][col] =
                    safe_divide<double>(rowTotals[row] * columnTotals[col], grandTotal);
                }
            }
        return expected;
        }

    /** @brief Calculates Pearson's chi-square statistic of a contingency table.
        @param table The observed counts, indexed by row and then column.
        @returns The sum of (observed - expected)^2 / expected over the cells, or NaN if
            the table is invalid (see expected_counts()).\n
            The degrees of freedom are (rows - 1) × (columns - 1).
        @par Citations:
            Agresti, Alan. *Categorical Data Analysis*. 3rd ed., Wiley, 2013.*/
    [[nodiscard]]
    inline double pearson_chi_square(const std::vector<std::vector<double>>& table)
        {
        const auto expected = expected_counts(table);
        if (expected.empty())
            {
            return std::numeric_limits<double>::quiet_NaN();
            }
        double chiSquare{ 0 };
        for (size_t row = 0; row < table.size(); ++row)
            {
            for (size_t col = 0; col < table[row].size(); ++col)
                {
                const double difference{ table[row][col] - expected[row][col] };
                chiSquare += safe_divide<double>(difference * difference, expected[row][col]);
                }
            }
        return chiSquare;
        }

    /** @brief Calculates the likelihood-ratio chi-square statistic (G^2) of a contingency table.
        @param table The observed counts, indexed by row and then column.
        @returns 2 × the sum of observed × ln(observed / expected) over the cells
            (empty cells add nothing), or NaN if the table is invalid
            (see expected_counts()).\n
            The degrees of freedom are (rows - 1) × (columns - 1).
        @par Citations:
            Agresti, Alan. *Categorical Data Analysis*. 3rd ed., Wiley, 2013.*/
    [[nodiscard]]
    inline double likelihood_ratio_chi_square(const std::vector<std::vector<double>>& table)
        {
        const auto expected = expected_counts(table);
        if (expected.empty())
            {
            return std::numeric_limits<double>::quiet_NaN();
            }
        double gSquare{ 0 };
        for (size_t row = 0; row < table.size(); ++row)
            {
            for (size_t col = 0; col < table[row].size(); ++col)
                {
                const double observed{ table[row][col] };
                if (observed > 0)
                    {
                    gSquare +=
                        observed * std::log(safe_divide<double>(observed, expected[row][col]));
                    }
                }
            }
        // rounding can leave a table with no association slightly below zero
        return std::max(0.0, 2 * gSquare);
        }

    /** @brief Calculates the adjusted standardized residuals of a contingency table.
        @details These show which cells have more (positive) or fewer (negative) observations
            than expected if the rows and columns were unrelated.\n
            They are z-scores, meaning how many standard errors a cell's count is from its
            expected count.\n
            A value beyond ~±1.96 is significant at the 0.05 level.
        @param table The observed counts, indexed by row and then column.
        @returns Each cell's (observed - expected) /
            sqrt(expected × (1 - row total / N) × (1 - column total / N)).\n
            Under independence, these roughly follow a standard normal distribution.\n
            Empty if the table is invalid (see expected_counts()).
        @par Citations:
            Agresti, Alan. *Categorical Data Analysis*. 3rd ed., Wiley, 2013.*/
    [[nodiscard]]
    inline std::vector<std::vector<double>>
    adjusted_residuals(const std::vector<std::vector<double>>& table)
        {
        const auto expected = expected_counts(table);
        if (expected.empty())
            {
            return {};
            }
        const size_t columnCount{ table.front().size() };
        std::vector<double> rowTotals(table.size(), 0.0);
        std::vector<double> columnTotals(columnCount, 0.0);
        double grandTotal{ 0 };
        for (size_t row = 0; row < table.size(); ++row)
            {
            for (size_t col = 0; col < columnCount; ++col)
                {
                rowTotals[row] += table[row][col];
                columnTotals[col] += table[row][col];
                grandTotal += table[row][col];
                }
            }

        std::vector<std::vector<double>> residuals(
            table.size(),
            std::vector<double>(columnCount, std::numeric_limits<double>::quiet_NaN()));
        for (size_t row = 0; row < table.size(); ++row)
            {
            for (size_t col = 0; col < columnCount; ++col)
                {
                const double cellVariance{
                    expected[row][col] * (1 - safe_divide<double>(rowTotals[row], grandTotal)) *
                    (1 - safe_divide<double>(columnTotals[col], grandTotal))
                };
                if (cellVariance > 0)
                    {
                    residuals[row][col] = safe_divide<double>(table[row][col] - expected[row][col],
                                                              std::sqrt(cellVariance));
                    }
                }
            }
        return residuals;
        }

    /** @brief Calculates Cramér's V, the strength of association in a contingency table.
        @param chiSquare Pearson's chi-square statistic of the table.
        @param observationCount The number of observations (the table's grand total).
        @param rowCount The number of rows in the table.
        @param columnCount The number of columns in the table.
        @returns The square root of chi-square / (N × (min(rows, columns) - 1)),
            from 0 (no association) to 1 (complete association).\n
            NaN if:
            - @p chiSquare is negative or not finite
            - @p observationCount is not positive or not finite
            - or there are fewer than two rows or columns
        @par Citations:
            Cramér, Harald. *Mathematical Methods of Statistics*.
            Princeton University Press, 1946.*/
    [[nodiscard]]
    inline double cramers_v(const double chiSquare, const double observationCount,
                            const size_t rowCount, const size_t columnCount)
        {
        if (!std::isfinite(chiSquare) || chiSquare < 0 || !std::isfinite(observationCount) ||
            observationCount <= 0 || rowCount < 2 || columnCount < 2)
            {
            return std::numeric_limits<double>::quiet_NaN();
            }
        const auto smallerDimension{ static_cast<double>(std::min(rowCount, columnCount)) };
        return std::min(1.0, std::sqrt(safe_divide<double>(chiSquare, observationCount *
                                                                          (smallerDimension - 1))));
        }

    /** @brief Solves a system of linear equations (A × x = b).
        @details Uses Gaussian elimination with partial pivoting.
        @param matrix The square matrix of coefficients (A), indexed by row and then column.
        @param values The right-hand side (b), with a value for each row of @p matrix.
        @returns The solution (x), or empty if:
            - @p matrix is empty or not square
            - @p values is a different size than @p matrix
            - a value is not finite
            - or @p matrix is singular (or nearly so)
        @par Citations:
            Golub, Gene H., and Charles F. Van Loan. *Matrix Computations*.
            4th ed., Johns Hopkins University Press, 2013.*/
    [[nodiscard]]
    inline std::vector<double> solve_linear_system(std::vector<std::vector<double>> matrix,
                                                   std::vector<double> values)
        {
        const size_t dimension{ matrix.size() };
        if (dimension == 0 || values.size() != dimension)
            {
            return {};
            }
        const auto isFinite = [](const double value) { return std::isfinite(value); };
        double largestValue{ 0 };
        for (const auto& row : matrix)
            {
            if (row.size() != dimension || !std::ranges::all_of(row, isFinite))
                {
                return {};
                }
            for (const auto value : row)
                {
                largestValue = std::max(largestValue, std::abs(value));
                }
            }
        if (!std::ranges::all_of(values, isFinite) || largestValue == 0)
            {
            return {};
            }
        // a pivot this small, compared to the matrix's values, is rounding error
        // left over from a singular matrix
        constexpr double RELATIVE_TOLERANCE{ 1e-10 };
        const double tolerance{ largestValue * RELATIVE_TOLERANCE };

        for (size_t col = 0; col < dimension; ++col)
            {
            // the row with the largest value in this column is the pivot
            size_t pivotRow{ col };
            for (size_t row = col + 1; row < dimension; ++row)
                {
                if (std::abs(matrix[row][col]) > std::abs(matrix[pivotRow][col]))
                    {
                    pivotRow = row;
                    }
                }
            if (std::abs(matrix[pivotRow][col]) <= tolerance)
                {
                return {};
                }
            std::swap(matrix[col], matrix[pivotRow]);
            std::swap(values[col], values[pivotRow]);

            for (size_t row = col + 1; row < dimension; ++row)
                {
                const double factor{ safe_divide<double>(matrix[row][col], matrix[col][col]) };
                for (size_t inner = col; inner < dimension; ++inner)
                    {
                    matrix[row][inner] -= factor * matrix[col][inner];
                    }
                values[row] -= factor * values[col];
                }
            }

        // back substitution, from the last row up
        std::vector<double> solution(dimension, 0.0);
        for (size_t step = 0; step < dimension; ++step)
            {
            const size_t row{ dimension - 1 - step };
            double sum{ values[row] };
            for (size_t col = row + 1; col < dimension; ++col)
                {
                sum -= matrix[row][col] * solution[col];
                }
            solution[row] = safe_divide<double>(sum, matrix[row][row]);
            }
        return solution;
        }

    /** @brief Calculates the generalized Cochran–Mantel–Haenszel statistic
            (general association) of contingency tables stratified by a third variable.
        @param strata The observed counts of each stratum, indexed by stratum, row,
            and then column. Every stratum has the same rows and columns.
        @returns The statistic, or NaN if:
            - there are fewer than two rows or columns
            - the strata are different sizes, or have rows of different lengths
            - a count is negative or not finite
            - no stratum has at least two observations
            - or a row or column has no observations in any stratum
            Strata with fewer than two observations are skipped.\n
            The degrees of freedom are (rows - 1) × (columns - 1).
            With two rows and two columns, this is the Mantel–Haenszel chi-square
            (without a continuity correction).
        @par Citations:
            Landis, J. Richard, Eugene R. Heyman, and Gary G. Koch.
            "Average Partial Association in Three-Way Contingency Tables: A Review and
            Discussion of Alternative Tests." *International Statistical Review*,
            vol. 46, no. 3, 1978, pp. 237–254.

            Mantel, Nathan, and William Haenszel. "Statistical Aspects of the Analysis of
            Data from Retrospective Studies of Disease." *Journal of the National Cancer
            Institute*, vol. 22, no. 4, 1959, pp. 719–748.*/
    [[nodiscard]]
    inline double
    cochran_mantel_haenszel(const std::vector<std::vector<std::vector<double>>>& strata)
        {
        if (strata.empty() || strata.front().size() < 2 || strata.front().front().size() < 2)
            {
            return std::numeric_limits<double>::quiet_NaN();
            }
        const size_t rowCount{ strata.front().size() };
        const size_t columnCount{ strata.front().front().size() };
        // the last row and column are left out, because the totals determine them
        const size_t freeRows{ rowCount - 1 };
        const size_t freeColumns{ columnCount - 1 };
        const size_t cellCount{ freeRows * freeColumns };

        // the observed minus the expected counts, and their covariance,
        // summed over the strata
        std::vector<double> differences(cellCount, 0.0);
        std::vector<std::vector<double>> covariance(cellCount, std::vector<double>(cellCount, 0.0));
        // each row's and column's total over the strata that are used
        std::vector<double> allRowTotals(rowCount, 0.0);
        std::vector<double> allColumnTotals(columnCount, 0.0);
        for (const auto& table : strata)
            {
            if (table.size() != rowCount)
                {
                return std::numeric_limits<double>::quiet_NaN();
                }
            std::vector<double> rowTotals(rowCount, 0.0);
            std::vector<double> columnTotals(columnCount, 0.0);
            double total{ 0 };
            for (size_t row = 0; row < rowCount; ++row)
                {
                if (table[row].size() != columnCount)
                    {
                    return std::numeric_limits<double>::quiet_NaN();
                    }
                for (size_t col = 0; col < columnCount; ++col)
                    {
                    const double count{ table[row][col] };
                    if (!std::isfinite(count) || count < 0)
                        {
                        return std::numeric_limits<double>::quiet_NaN();
                        }
                    rowTotals[row] += count;
                    columnTotals[col] += count;
                    total += count;
                    }
                }
            if (total < 2)
                {
                continue;
                }
            for (size_t row = 0; row < rowCount; ++row)
                {
                allRowTotals[row] += rowTotals[row];
                }
            for (size_t col = 0; col < columnCount; ++col)
                {
                allColumnTotals[col] += columnTotals[col];
                }

            for (size_t row = 0; row < freeRows; ++row)
                {
                for (size_t col = 0; col < freeColumns; ++col)
                    {
                    differences[(row * freeColumns) + col] +=
                        table[row][col] -
                        safe_divide<double>(rowTotals[row] * columnTotals[col], total);
                    }
                }

            const double scale{ total * total * (total - 1) };
            for (size_t row = 0; row < freeRows; ++row)
                {
                for (size_t otherRow = 0; otherRow < freeRows; ++otherRow)
                    {
                    const double rowTerm{ ((row == otherRow) ? total * rowTotals[row] : 0.0) -
                                          (rowTotals[row] * rowTotals[otherRow]) };
                    for (size_t col = 0; col < freeColumns; ++col)
                        {
                        for (size_t otherCol = 0; otherCol < freeColumns; ++otherCol)
                            {
                            const double columnTerm{
                                ((col == otherCol) ? total * columnTotals[col] : 0.0) -
                                (columnTotals[col] * columnTotals[otherCol])
                            };
                            covariance[(row * freeColumns) + col]
                                      [(otherRow * freeColumns) + otherCol] +=
                                safe_divide<double>(rowTerm * columnTerm, scale);
                            }
                        }
                    }
                }
            }
        // a row or column with no observations (or no usable strata) makes the
        // covariance singular
        const auto isEmpty = [](const double marginalTotal) { return marginalTotal <= 0; };
        if (std::ranges::any_of(allRowTotals, isEmpty) ||
            std::ranges::any_of(allColumnTotals, isEmpty))
            {
            return std::numeric_limits<double>::quiet_NaN();
            }

        // the statistic is transpose(differences) * covariance^-1 * differences
        const auto solution = solve_linear_system(covariance, differences);
        if (solution.empty())
            {
            return std::numeric_limits<double>::quiet_NaN();
            }
        return std::max(0.0, std::inner_product(differences.cbegin(), differences.cend(),
                                                solution.cbegin(), 0.0));
        }

    /** @brief Calculates the Mantel–Haenszel common odds ratio of 2×2 tables
            stratified by a third variable.
        @param strata The observed counts of each stratum, indexed by stratum, row,
            and then column.
        @returns The sum of (a × d / n) divided by the sum of (b × c / n) over the strata,
            where a and b are a stratum's first row, c and d are its second row,
            and n is its total.\n
            NaN if:
            - a stratum isn't two rows by two columns
            - a count is negative or not finite
            - or the sum of (b × c / n) is zero
            Strata with fewer than two observations are skipped.
        @par Citations:
            Mantel, Nathan, and William Haenszel. "Statistical Aspects of the Analysis of
            Data from Retrospective Studies of Disease." *Journal of the National Cancer
            Institute*, vol. 22, no. 4, 1959, pp. 719–748.*/
    [[nodiscard]]
    inline double
    mantel_haenszel_odds_ratio(const std::vector<std::vector<std::vector<double>>>& strata)
        {
        double numerator{ 0 };
        double denominator{ 0 };
        for (const auto& table : strata)
            {
            if (table.size() != 2 || table[0].size() != 2 || table[1].size() != 2)
                {
                return std::numeric_limits<double>::quiet_NaN();
                }
            double total{ 0 };
            for (const auto& row : table)
                {
                for (const auto count : row)
                    {
                    if (!std::isfinite(count) || count < 0)
                        {
                        return std::numeric_limits<double>::quiet_NaN();
                        }
                    total += count;
                    }
                }
            if (total < 2)
                {
                continue;
                }
            numerator += safe_divide<double>(table[0][0] * table[1][1], total);
            denominator += safe_divide<double>(table[0][1] * table[1][0], total);
            }
        return (denominator > 0) ? safe_divide<double>(numerator, denominator) :
                                   std::numeric_limits<double>::quiet_NaN();
        }

    /** @brief Calculates the two-sided p-value of a z-test comparing two proportions.
        @param successes1 The number of successes in the first group.
        @param total1 The number of observations in the first group.
        @param successes2 The number of successes in the second group.
        @param total2 The number of observations in the second group.
        @returns The p-value, using the pooled proportion for the standard error.\n
            This matches a chi-square test of the 2×2 table (without a continuity correction).\n
            NaN if:
            - a total is not positive
            - a count is negative, larger than its total, or not finite
            - or every observation is a success (or none are)
        @par Citations:
            Agresti, Alan. *Categorical Data Analysis*. 3rd ed., Wiley, 2013.*/
    [[nodiscard]]
    inline double two_proportion_p_value(const double successes1, const double total1,
                                         const double successes2, const double total2)
        {
        const auto isValid = [](const double successes, const double total)
        {
            return std::isfinite(successes) && std::isfinite(total) && total > 0 &&
                   successes >= 0 && successes <= total;
        };
        if (!isValid(successes1, total1) || !isValid(successes2, total2))
            {
            return std::numeric_limits<double>::quiet_NaN();
            }
        const double pooled{ safe_divide<double>(successes1 + successes2, total1 + total2) };
        const double differenceVariance{ pooled * (1 - pooled) *
                                         (safe_divide<double>(1.0, total1) +
                                          safe_divide<double>(1.0, total2)) };
        if (differenceVariance <= 0)
            {
            return std::numeric_limits<double>::quiet_NaN();
            }
        const double zScore{ safe_divide<double>(safe_divide<double>(successes1, total1) -
                                                     safe_divide<double>(successes2, total2),
                                                 std::sqrt(differenceVariance)) };
        return std::erfc(std::abs(zScore) / std::numbers::sqrt2);
        }

    /** @brief Adjusts p-values for multiple comparisons using Holm's step-down method.
        @param pValues The p-values.
        @returns The adjusted p-values, in the same order as @p pValues.\n
            The smallest p-value is multiplied by the number of tests, the next smallest by
            one fewer, and so on. An adjusted value is never smaller than the one before it
            and is capped at 1.\n
            NaN and values outside [0, 1] are returned as NaN and aren't counted as tests.
        @par Citations:
            Holm, Sture. "A Simple Sequentially Rejective Multiple Test Procedure."
            *Scandinavian Journal of Statistics*, vol. 6, no. 2, 1979, pp. 65–70.*/
    [[nodiscard]]
    inline std::vector<double> holm_adjusted_p_values(const std::vector<double>& pValues)
        {
        std::vector<double> adjusted(pValues.size(), std::numeric_limits<double>::quiet_NaN());
        std::vector<size_t> order;
        order.reserve(pValues.size());
        for (size_t i = 0; i < pValues.size(); ++i)
            {
            if (std::isfinite(pValues[i]) && pValues[i] >= 0 && pValues[i] <= 1)
                {
                order.push_back(i);
                }
            }
        std::ranges::stable_sort(order, [&pValues](const size_t lhv, const size_t rhv)
                                 { return pValues[lhv] < pValues[rhv]; });

        const auto testCount{ static_cast<double>(order.size()) };
        double runningMax{ 0 };
        for (size_t rank = 0; rank < order.size(); ++rank)
            {
            runningMax = std::max(runningMax,
                                  (testCount - static_cast<double>(rank)) * pValues[order[rank]]);
            adjusted[order[rank]] = std::min(1.0, runningMax);
            }
        return adjusted;
        }

    /** @brief Calculates the quantile (inverse CDF) for a t-distribution.
        @details Uses Newton-Raphson iteration to find the t-value corresponding
            to a given probability. This is useful for computing critical values
            for confidence intervals.
        @param p The probability (0 < p < 1), typically 0.975 for a 95% two-tailed CI.
        @param df The degrees of freedom (must be positive).
        @returns The t-value such that P(T <= t) = p, or NaN if inputs are invalid
            or the p-value calculation does not converge.
        @par Citations:
            Abramowitz, Milton, and Irene A. Stegun.
            *Handbook of Mathematical Functions with Formulas, Graphs, and Mathematical Tables*.
            9th printing, Dover Publications, 1965.*/
    [[nodiscard]]
    inline double t_distribution_quantile(double p, double df)
        {
        if (df <= 0.0 || !std::isfinite(p) || !std::isfinite(df) || p <= 0.0 || p >= 1.0)
            {
            return std::numeric_limits<double>::quiet_NaN();
            }

        // initial estimate using normal approximation for large df
        // for smaller df, use a rough approximation
        double t = 0.0;
        if (df > 30)
            {
            // use normal approximation: Φ^(-1)(p) ≈ t for large df
            // Abramowitz & Stegun 26.2.23 rational approximation
            const double q = (p > 0.5) ? (1.0 - p) : p;
            const double w = std::sqrt(-2.0 * std::log(q));
            constexpr double c0 = 2.515517;
            constexpr double c1 = 0.802853;
            constexpr double c2 = 0.010328;
            constexpr double d1 = 1.432788;
            constexpr double d2 = 0.189269;
            constexpr double d3 = 0.001308;
            t = w - safe_divide<double>(c0 + c1 * w + c2 * w * w,
                                        1.0 + d1 * w + d2 * w * w + d3 * w * w * w);
            if (p < 0.5)
                {
                t = -t;
                }
            }
        else
            {
            // start with a reasonable guess based on the sign
            t = (p > 0.5) ? 1.0 : -1.0;
            }

        // Newton-Raphson iteration
        constexpr double eps{ 1e-10 };
        constexpr size_t maxIter{ 50 };

        for (size_t iter = 0; iter < maxIter; ++iter)
            {
            // current CDF value P(T <= t)
            // t_distribution_p_value returns two-tailed: 2 * P(T > |t|)
            // for t >= 0: P(T <= t) = 1 - P(T > t) = 1 - p_two_tailed/2
            // for t < 0:  P(T <= t) = P(T > |t|) = p_two_tailed/2
            const double pTwoTailed = t_distribution_p_value(t, df);
            const double currentP = (t >= 0.0) ? (1.0 - 0.5 * pTwoTailed) : (0.5 * pTwoTailed);

            const double error = currentP - p;
            if (std::abs(error) < eps)
                {
                break;
                }

            // PDF of t-distribution for the derivative
            // f(t) = Γ((df+1)/2) / (sqrt(df*π) * Γ(df/2)) * (1 + t²/df)^(-(df+1)/2)
            const double logPdf =
                std::lgamma((df + 1.0) * 0.5) - std::lgamma(df * 0.5) -
                0.5 * std::log(df * std::numbers::pi) -
                ((df + 1.0) * 0.5) * std::log(1.0 + safe_divide<double>(t * t, df));
            const double pdf = std::exp(logPdf);

            if (pdf < 1e-300)
                {
                // avoid division by very small numbers
                break;
                }

            // Newton step
            t -= safe_divide<double>(error, pdf);
            }

        return t;
        }

    /** @brief Performs simple linear regression (ordinary least squares).
        @details Fits the model `Y = beta_0 + beta_1 * X` using the least squares method.
        @param xData The independent variable values.
        @param yData The dependent variable values.
        @returns A linear_regression_results struct containing all computed statistics.\n
            Returns a default (invalid) result if fewer than 2 valid pairs exist.
        @note Uses pairwise deletion when NaN values are encountered.
        @par Citations:
            Kutner, Michael H., et al. *Applied Linear Statistical Models*. 5th ed.,
            McGraw-Hill/Irwin, 2004.*/
    [[nodiscard]]
    inline linear_regression_results linear_regression(const std::vector<double>& xData,
                                                       const std::vector<double>& yData)
        {
        linear_regression_results results;

        if (xData.size() != yData.size() || xData.size() < 2)
            {
            return results;
            }

        double n{ 0.0 };
        double meanX{ 0.0 }, meanY{ 0.0 };
        double ssXX{ 0.0 }, ssYY{ 0.0 }, ssXY{ 0.0 };

        // filter NaN and apply Welford's algorithm
        for (size_t i = 0; i < xData.size(); ++i)
            {
            const double x = xData[i];
            const double y = yData[i];

            if (std::isfinite(x) && std::isfinite(y))
                {
                n += 1.0;
                const double dx = x - meanX;
                const double dy = y - meanY;

                // update means
                meanX += dx / n;
                meanY += dy / n;

                // update sums of squares and cross-products
                // using the updated mean for the second factor provides better stability
                ssXX += dx * (x - meanX);
                ssYY += dy * (y - meanY);
                ssXY += dx * (y - meanY);
                }
            }

        results.n = static_cast<size_t>(n);
        results.mean_x = meanX;
        results.ss_xx = ssXX;
        if (results.n < 2 || ssXX == 0.0)
            {
            return results;
            }

        // slope and intercept
        results.slope = safe_divide<double>(ssXY, ssXX);
        results.intercept = meanY - results.slope * meanX;

        // correlation and R-Squared
        if (ssYY > 0.0)
            {
            results.correlation = safe_divide<double>(ssXY, std::sqrt(ssXX * ssYY));
            results.r_squared = results.correlation * results.correlation;
            }
        else
            {
            // variance is zero, so R-squared is undefined
            results.correlation = std::numeric_limits<double>::quiet_NaN();
            results.r_squared = std::numeric_limits<double>::quiet_NaN();
            }

        // residuals and p-value
        const double dfError{ n - 2.0 };
        // for ssRes, summing squared residuals directly is safest,
        // but requires a second pass. Using the algebraic identity below:
        const double ssRes = std::max(0.0, ssYY - results.slope * ssXY);

        if (dfError > 0.0)
            {
            // calculate the basic errors
            // (use standard division to allow tiny numbers)
            const auto mse = safe_divide<double>(ssRes, dfError);
            results.standard_error = std::sqrt(mse);

            // always calculate slope_standard_error if ssXX is valid
            const double sqrt_ssXX = std::sqrt(ssXX);
            if (sqrt_ssXX > 0.0)
                {
                results.slope_standard_error =
                    safe_divide<double>(results.standard_error, sqrt_ssXX);

                // handle the t-statistic and p-value
                if (results.slope_standard_error > 0.0)
                    {
                    // tiny error results in a massive t-stat and tiny p-value
                    results.t_statistic =
                        safe_divide<double>(results.slope, results.slope_standard_error);
                    results.p_value = t_distribution_p_value(results.t_statistic, dfError);
                    }
                else
                    {
                    // This is the "perfect fit" way: standard error is exactly 0.0.
                    // If the slope is not zero, the t-stat is infinite and v-value is 0.
                    if (results.slope != 0.0)
                        {
                        results.t_statistic = std::numeric_limits<double>::infinity();
                        results.p_value = 0.0;
                        }
                    else
                        {
                        // flat horizontal line (slope 0, error 0)
                        results.t_statistic = 0.0;
                        results.p_value = 1.0;
                        }
                    }
                }
            }

        return results;
        }
    } // namespace statistics

/** @}*/

#endif // WISTERIA_STATISTICS_H
