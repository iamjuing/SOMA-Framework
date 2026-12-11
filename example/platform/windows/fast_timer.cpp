// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "platform/windows/fast_timer.h"

#include <windows.h>

#include <cstdint>
#include <cstdlib>
#include <limits>

#include "soma_config.h"

namespace
{
    uint64_t g_counter_frequency = 0u;
}

bool initialize_windows_fast_timer( void )
{
    LARGE_INTEGER frequency {};
    bool initialized = false;

    if( QueryPerformanceFrequency( &frequency ) != FALSE && frequency.QuadPart > 0 )
    {
        const uint64_t value = static_cast<uint64_t>( frequency.QuadPart );
        // Bound the fractional conversion below, without relying on 128-bit math.
        if( value <= std::numeric_limits<uint64_t>::max() / SOMA_CONFIG_FAST_TIMER_FREQUENCY_HZ )
        {
            g_counter_frequency = value;
            initialized = true;
        }
    }

    return initialized;
}

extern "C" uint64_t soma_windows_fast_timer_count( void )
{
    LARGE_INTEGER counter {};
    if( g_counter_frequency == 0u || QueryPerformanceCounter( &counter ) == FALSE )
    {
        ExitProcess( EXIT_FAILURE );
    }

    const uint64_t ticks = static_cast<uint64_t>( counter.QuadPart );

    return ( ticks / g_counter_frequency ) * SOMA_CONFIG_FAST_TIMER_FREQUENCY_HZ +
           ( ( ticks % g_counter_frequency ) * SOMA_CONFIG_FAST_TIMER_FREQUENCY_HZ ) / g_counter_frequency;
}
