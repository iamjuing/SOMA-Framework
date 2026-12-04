// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef SOMA_CONFIG_WRAPPER_H_
#define SOMA_CONFIG_WRAPPER_H_

#include <stdint.h>
#include <soma_config.h>

#ifdef SOMA_CONFIG_GET_TASK_PROFILING_COUNTER
    #error Replace SOMA_CONFIG_GET_TASK_PROFILING_COUNTER with the three SOMA_CONFIG_FAST_TIMER settings.
#endif

#if defined( SOMA_CONFIG_FAST_TIMER_COUNT ) || defined( SOMA_CONFIG_FAST_TIMER_FREQUENCY_HZ ) || \
    defined( SOMA_CONFIG_FAST_TIMER_COUNTER_TYPE )
    #if !defined( SOMA_CONFIG_FAST_TIMER_COUNT ) || !defined( SOMA_CONFIG_FAST_TIMER_COUNTER_TYPE )
        #error Define all three SOMA_CONFIG_FAST_TIMER settings together.
    #endif
    #if !defined( SOMA_CONFIG_FAST_TIMER_FREQUENCY_HZ ) || SOMA_CONFIG_FAST_TIMER_FREQUENCY_HZ <= 0 || \
    SOMA_CONFIG_FAST_TIMER_FREQUENCY_HZ > UINT32_MAX
        #error Define SOMA_CONFIG_FAST_TIMER_FREQUENCY_HZ as a positive integer no greater than UINT32_MAX.
    #endif
#endif

#if !defined( SOMA_CONFIG_CPU_CLOCK_HZ ) || SOMA_CONFIG_CPU_CLOCK_HZ <= 0
    #error Define SOMA_CONFIG_CPU_CLOCK_HZ in soma_config.h as a positive clock frequency.
#endif

#if !defined( SOMA_CONFIG_TICK_RATE_HZ ) || SOMA_CONFIG_TICK_RATE_HZ <= 0
    #error Define SOMA_CONFIG_TICK_RATE_HZ in soma_config.h as a positive tick frequency.
#endif

#if !defined( SOMA_CONFIG_IDLE_TASK_STACK_SIZE_BYTES ) || SOMA_CONFIG_IDLE_TASK_STACK_SIZE_BYTES <= 0
    #error Define SOMA_CONFIG_IDLE_TASK_STACK_SIZE_BYTES in soma_config.h as a positive byte count.
#endif

#if !defined( SOMA_CONFIG_TICK_TYPE_WIDTH_BITS ) || \
    ( SOMA_CONFIG_TICK_TYPE_WIDTH_BITS != 16 && SOMA_CONFIG_TICK_TYPE_WIDTH_BITS != 32 && SOMA_CONFIG_TICK_TYPE_WIDTH_BITS != 64 )
    #error Define SOMA_CONFIG_TICK_TYPE_WIDTH_BITS in soma_config.h as 16, 32, or 64.
#endif

// default values for optional configuration parameters
#ifndef SOMA_CONFIG_TASK_WAIT_CHUNK_MS
    #define SOMA_CONFIG_TASK_WAIT_CHUNK_MS 0u
#endif

#ifndef SOMA_CONFIG_MAX_FREERTOS_QUEUE_COUNT
    #define SOMA_CONFIG_MAX_FREERTOS_QUEUE_COUNT 0u
#endif

#endif // SOMA_CONFIG_WRAPPER_H_
