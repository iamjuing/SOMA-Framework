// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include <cstdint>
#include <limits>
#include <numeric>
#include <type_traits>

#include "FreeRTOS/include/FreeRTOS.h"
#include "FreeRTOS/include/task.h"

#include "internal.h"
#include "soma/internal/port_traits.h"
#include "soma/runtime/critical_section.h"
#include "soma/time.h"

namespace SOMA
{
    namespace Internal
    {
        TickType_t milliseconds_to_ticks( uint32_t time_ms )
        {
            const uint64_t ticks = milliseconds_to_ticks_wide( time_ms );

            ASSERT( ticks <= std::numeric_limits<TickType_t>::max() );

            return static_cast<TickType_t>( ticks );
        }

        uint32_t ticks_to_milliseconds( TickType_t ticks )
        {
            const uint64_t ticks_64 = static_cast<uint64_t>( ticks );
            const uint64_t whole_seconds = ticks_64 / c_tick_rate_hz;
            const uint64_t fractional_ticks = ticks_64 % c_tick_rate_hz;
            const uint64_t fractional_ms = ( ( fractional_ticks * 1000u ) + c_tick_rate_hz - 1u ) /
                                           c_tick_rate_hz;
            const uint64_t max_time_ms = std::numeric_limits<uint32_t>::max();
            uint32_t rv_time_ms = static_cast<uint32_t>( max_time_ms );

            if( fractional_ms <= max_time_ms &&
                whole_seconds <= ( ( max_time_ms - fractional_ms ) / 1000u ) )
            {
                rv_time_ms = static_cast<uint32_t>( ( whole_seconds * 1000u ) + fractional_ms );
            }

            return rv_time_ms;
        }

        TickType_t tick_count( void )
        {
            const TickType_t rv_tick_count = xTaskGetTickCount();

            return rv_tick_count;
        }

        TickType_t ticks_remaining( TickType_t deadline )
        {
            const TickType_t ticks_to_deadline = deadline - tick_count();
            TickType_t rv_ticks_remaining = 0;

            if( ( ticks_to_deadline > 0u ) && ( ticks_to_deadline <= max_interval<TickType_t>() ) )
            {
                rv_ticks_remaining = ticks_to_deadline;
            }

            return rv_ticks_remaining;
        }

        template<uint64_t Units_per_second>
        static uint64_t uptime_in_units( void )
        {
            TimeOut_t tick_state;
            {
                Critical_section_guard guard;

                vTaskInternalSetTimeOutState( &tick_state );
            }

            uint64_t total_ticks = static_cast<uint64_t>( tick_state.xTimeOnEntering );

            if constexpr( std::numeric_limits<TickType_t>::digits < 64 )
            {
                const uint64_t ticks_per_overflow = static_cast<uint64_t>( std::numeric_limits<TickType_t>::max() ) + 1u;

                using Overflow_count_t = std::make_unsigned_t<decltype( tick_state.xOverflowCount )>;

                const uint64_t overflow_count = static_cast<Overflow_count_t>( tick_state.xOverflowCount );

                total_ticks += overflow_count * ticks_per_overflow;
            }

            uint64_t rv_uptime;

            if constexpr( ( Units_per_second % c_tick_rate_hz ) == 0u )
            {
                rv_uptime = total_ticks * ( Units_per_second / c_tick_rate_hz );
            }
            else
            {
                // Scale the quotient and remainder separately to avoid overflowing the full tick count.
                const uint64_t whole_seconds = total_ticks / c_tick_rate_hz;
                const uint64_t fractional_ticks = total_ticks % c_tick_rate_hz;
                const uint64_t fractional_units = ( fractional_ticks * Units_per_second ) / c_tick_rate_hz;

                rv_uptime = ( whole_seconds * Units_per_second ) + fractional_units;
            }

            return rv_uptime;
        }
    } // namespace Internal

    namespace Time
    {
#if defined( SOMA_CONFIG_FAST_TIMER_COUNT )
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

            template<typename Tick_count_t>
            void wait_for_ticks( Tick_count_t remaining_ticks )
            {
                Fast_timer_counter_t previous = SOMA_CONFIG_FAST_TIMER_COUNT();
                for( ;; )
                {
                    const Fast_timer_counter_t current = SOMA_CONFIG_FAST_TIMER_COUNT();
                    // Unsigned subtraction handles rollover between timer reads.
                    const Fast_timer_counter_t elapsed = current - previous;

                    if( elapsed >= remaining_ticks )
                    {
                        return;
                    }

                    remaining_ticks -= static_cast<Tick_count_t>( elapsed );
                    previous = current;
                }
            }

            template<uint32_t Units_per_second>
            void busy_wait( uint32_t duration )
            {
                if( duration == 0u )
                {
                    return;
                }

                constexpr uint32_t c_frequency = Stopwatch::frequency_hz();
                constexpr uint32_t c_common_factor = std::gcd( c_frequency, Units_per_second );
                constexpr uint32_t c_tick_numerator = c_frequency / c_common_factor;
                constexpr uint32_t c_tick_denominator = Units_per_second / c_common_factor;
                // Round up and add one tick to cover the initial partial timer tick.
                constexpr uint32_t c_rounding_offset = c_tick_denominator - 1u + c_tick_denominator;
                constexpr uint32_t c_max_short_duration = ( std::numeric_limits<uint32_t>::max() - c_rounding_offset ) /
                                                          c_tick_numerator;

                if( duration <= c_max_short_duration )
                {
                    const uint32_t ticks = ( duration * c_tick_numerator + c_rounding_offset ) / c_tick_denominator;

                    wait_for_ticks( ticks );
                }
                else
                {
                    const uint64_t ticks = ( static_cast<uint64_t>( duration ) * c_tick_numerator + c_rounding_offset ) /
                                           c_tick_denominator;

                    wait_for_ticks( ticks );
                }
            }
        }

        void busy_wait_us( uint32_t duration_us )
        {
            busy_wait<1'000'000u>( duration_us );
        }

        void busy_wait_ns( uint32_t duration_ns )
        {
            busy_wait<1'000'000'000u>( duration_ns );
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
#endif

        uint64_t Stamp::elapsed_since_ms( const Stamp& earlier ) const
        {
            return m_timestamp_ms >= earlier.m_timestamp_ms ? m_timestamp_ms - earlier.m_timestamp_ms : 0u;
        }

        uint64_t Stamp::elapsed_ms( void ) const
        {
            return Stamp::now().elapsed_since_ms( *this );
        }

        uint64_t Stamp::remaining_ms( void ) const
        {
            return elapsed_since_ms( Stamp::now() );
        }

        bool Stamp::operator<( const Stamp& rhs ) const
        {
            return m_timestamp_ms < rhs.m_timestamp_ms;
        }

        bool Stamp::operator>( const Stamp& rhs ) const
        {
            return m_timestamp_ms > rhs.m_timestamp_ms;
        }

        bool Stamp::passed( void ) const
        {
            return uptime_ms() >= m_timestamp_ms;
        }

        Stamp Stamp::now( void )
        {
            return Stamp { uptime_ms() };
        }

        Stamp Stamp::after_ms( uint64_t duration_ms )
        {
            const uint64_t current_ms = uptime_ms();
            const uint64_t max_ms = std::numeric_limits<uint64_t>::max();

            return Stamp { duration_ms > max_ms - current_ms ? max_ms : current_ms + duration_ms };
        }

        uint64_t uptime_ms( void )
        {
            return Internal::uptime_in_units<1000u>();
        }

        uint64_t uptime_us( void )
        {
            uint64_t rv_uptime_us;

            if constexpr( ( 1000u % Internal::c_tick_rate_hz ) == 0u )
            {
                rv_uptime_us = uptime_ms() * 1000u;
            }
            else
            {
                rv_uptime_us = Internal::uptime_in_units<1'000'000u>();
            }

            return rv_uptime_us;
        }
    } // namespace Time
} // namespace SOMA
