// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "soma/time/stopwatch.h"

#if defined( SOMA_CONFIG_FAST_TIMER_COUNT )
#include <limits>
#include <type_traits>

namespace SOMA
{
    namespace Time
    {
        namespace
        {
            using Fast_timer_counter_t = SOMA_CONFIG_FAST_TIMER_COUNTER_TYPE;

            static_assert( std::is_same_v<Fast_timer_counter_t, uint32_t> ||
                           std::is_same_v<Fast_timer_counter_t, uint64_t>,
                           "The fast timer requires uint32_t or uint64_t counters." );
            static_assert( std::is_same_v<std::remove_cv_t<std::remove_reference_t<decltype( SOMA_CONFIG_FAST_TIMER_COUNT() )>>,
                                          Fast_timer_counter_t>,
                           "The fast timer read must return SOMA_CONFIG_FAST_TIMER_COUNTER_TYPE." );

            uint64_t ticks_to_units( Fast_timer_counter_t ticks,
                                     uint32_t units_per_second )
            {
                const uint64_t frequency = SOMA_CONFIG_FAST_TIMER_FREQUENCY_HZ;
                const uint64_t whole_seconds = ticks / frequency;
                const uint64_t fractional_ticks = ticks % frequency;
                const uint64_t max_seconds = std::numeric_limits<uint64_t>::max() / units_per_second;

                if( whole_seconds > max_seconds )
                {
                    return std::numeric_limits<uint64_t>::max();
                }

                const uint64_t whole_units = whole_seconds * units_per_second;
                const uint64_t fractional_units = ( fractional_ticks * units_per_second ) / frequency;

                if( fractional_units > std::numeric_limits<uint64_t>::max() - whole_units )
                {
                    return std::numeric_limits<uint64_t>::max();
                }

                return whole_units + fractional_units;
            }
        }

        uint64_t Stopwatch::ticks_to_us( Counter_t ticks )
        {
            return ticks_to_units( ticks, 1'000'000u );
        }

        uint64_t Stopwatch::ticks_to_ns( Counter_t ticks )
        {
            return ticks_to_units( ticks, 1'000'000'000u );
        }

        uint64_t Stopwatch::elapsed_us( void ) const
        {
            return ticks_to_us( elapsed_ticks() );
        }

        uint64_t Stopwatch::elapsed_ns( void ) const
        {
            return ticks_to_ns( elapsed_ticks() );
        }
    } // namespace Time
} // namespace SOMA
#endif
