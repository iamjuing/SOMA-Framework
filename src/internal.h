// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#pragma once

#include "soma/config.h"
#include "soma/internal/port_traits.h"
#include "FreeRTOS/include/FreeRTOS.h"
#include "FreeRTOS/include/task.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <limits>

namespace SOMA
{
    namespace Internal
    {
        constexpr uint32_t c_no_notification_bits = 0u;
        constexpr uint32_t c_all_notification_bits = std::numeric_limits<uint32_t>::max();

        inline std::atomic_bool g_application_launched { false };

        template<typename T>
        constexpr T max_interval( void )
        {
            return std::numeric_limits<T>::max() >> 1u;
        }

        constexpr uint64_t milliseconds_to_ticks_wide( uint32_t time_ms )
        {
            return ( static_cast<uint64_t>( time_ms ) * c_tick_rate_hz ) / 1000u;
        }

        static_assert( SOMA_CONFIG_TASK_WAIT_CHUNK_MS >= 0 &&
                       SOMA_CONFIG_TASK_WAIT_CHUNK_MS <= std::numeric_limits<uint32_t>::max(),
                       "SOMA_CONFIG_TASK_WAIT_CHUNK_MS must be zero or a positive uint32_t millisecond interval." );

        static_assert( SOMA_CONFIG_TASK_WAIT_CHUNK_MS == 0 ||
                       ( milliseconds_to_ticks_wide( SOMA_CONFIG_TASK_WAIT_CHUNK_MS ) > 0u &&
                         milliseconds_to_ticks_wide( SOMA_CONFIG_TASK_WAIT_CHUNK_MS ) < portMAX_DELAY ),
                       "An enabled SOMA_CONFIG_TASK_WAIT_CHUNK_MS must convert to at least one tick and less than portMAX_DELAY." );

        constexpr TickType_t c_wait_chunk_ticks =
            static_cast<TickType_t>( milliseconds_to_ticks_wide( SOMA_CONFIG_TASK_WAIT_CHUNK_MS ) );
        constexpr TickType_t c_maximum_finite_wait_ticks = portMAX_DELAY - 1u;
        constexpr TickType_t c_indefinite_wait_ticks = c_wait_chunk_ticks == 0u ?
                                                       portMAX_DELAY : c_wait_chunk_ticks;
        constexpr TickType_t c_finite_wait_limit_ticks = c_wait_chunk_ticks == 0u ?
                                                         c_maximum_finite_wait_ticks : c_wait_chunk_ticks;

        // FreeRTOS reserves portMAX_DELAY for indefinite waits.
        template<typename Wait, typename ... Args>
        bool wait_with_timeout( TickType_t timeout_ticks,
                                Wait wait,
                                Args&... args )
        {
            if( timeout_ticks <= c_finite_wait_limit_ticks )
            {
                return wait( args ..., timeout_ticks ) != pdFALSE;
            }

            TimeOut_t timeout;

            vTaskSetTimeOutState( &timeout );

            do
            {
                if( wait( args ..., std::min( timeout_ticks, c_finite_wait_limit_ticks ) ) != pdFALSE )
                {
                    return true;
                }
            } while( xTaskCheckForTimeOut( &timeout, &timeout_ticks ) == pdFALSE );

            return false;
        }

        TickType_t milliseconds_to_ticks( uint32_t time_ms );

        template<typename Wait, typename ... Args>
        bool wait_with_timeout_ms( uint32_t timeout_ms,
                                   Wait wait,
                                   Args&... args )
        {
            uint64_t remaining_ticks = milliseconds_to_ticks_wide( timeout_ms );

            // A synchronization timeout may span more than one native wait.
            while( remaining_ticks > c_maximum_finite_wait_ticks )
            {
                if( wait_with_timeout( c_maximum_finite_wait_ticks, wait, args ... ) )
                {
                    return true;
                }

                remaining_ticks -= c_maximum_finite_wait_ticks;
            }

            return wait_with_timeout( static_cast<TickType_t>( remaining_ticks ), wait, args ... );
        }

        uint32_t ticks_to_milliseconds( TickType_t ticks );
        TickType_t tick_count( void );
        TickType_t ticks_remaining( TickType_t deadline );

        inline bool ticks_before( TickType_t lhs,
                                  TickType_t rhs )
        {
            const TickType_t tick_difference = lhs - rhs;
            const bool rv_before = tick_difference > max_interval<TickType_t>();

            return rv_before;
        }

        bool wait_task_notification_ticks( uint32_t& out_notification_value,
                                           uint32_t clear_on_entry_mask,
                                           uint32_t clear_on_exit_mask,
                                           TickType_t timeout_ticks );
    }
}
