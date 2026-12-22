// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef SOMA_TIME_H_
#define SOMA_TIME_H_

#include <cstdint>

#include "soma/config.h"
#include "soma/time/stamp.h"
#include "soma/time/stopwatch.h"

namespace SOMA
{
    namespace Time
    {
        /// @brief Returns elapsed time since the scheduler started, at scheduler tick resolution.
        uint64_t uptime_ms( void );
        uint64_t uptime_us( void );

#if defined( SOMA_CONFIG_FAST_TIMER_COUNT )
        void busy_wait_us( uint32_t duration_us );
        void busy_wait_ns( uint32_t duration_ns );
#endif
    } // namespace Time
} // namespace SOMA

#endif // SOMA_TIME_H_
