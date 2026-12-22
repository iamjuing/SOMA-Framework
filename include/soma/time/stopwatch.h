// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef SOMA_TIME_STOPWATCH_H_
#define SOMA_TIME_STOPWATCH_H_

#include <cstdint>

#include "soma/config.h"

#if defined( SOMA_CONFIG_FAST_TIMER_COUNT )
namespace SOMA
{
    namespace Time
    {
        /// @brief Measures elapsed time using the configured free-running fast timer.
        /// Call start() before reading an elapsed value. Measurements must be shorter
        /// than one full counter wrap. Elapsed time includes preemption and interrupts.
        class Stopwatch
        {
        public:
            using Counter_t = SOMA_CONFIG_FAST_TIMER_COUNTER_TYPE;

            Stopwatch( void ) = default;

            void start( void );

            Counter_t elapsed_ticks( void ) const;
            uint64_t elapsed_us( void ) const;
            uint64_t elapsed_ns( void ) const;

            static constexpr uint32_t frequency_hz( void )
            {
                return SOMA_CONFIG_FAST_TIMER_FREQUENCY_HZ;
            }

            static uint64_t ticks_to_us( Counter_t ticks );
            static uint64_t ticks_to_ns( Counter_t ticks );

        private:
            Counter_t m_start { 0u };
        };

        inline void Stopwatch::start( void )
        {
            m_start = SOMA_CONFIG_FAST_TIMER_COUNT();
        }

        inline Stopwatch::Counter_t Stopwatch::elapsed_ticks( void ) const
        {
            return static_cast<Counter_t>( SOMA_CONFIG_FAST_TIMER_COUNT() - m_start );
        }
    } // namespace Time
} // namespace SOMA
#endif

#endif // SOMA_TIME_STOPWATCH_H_
