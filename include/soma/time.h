// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef SOMA_TIME_H_
#define SOMA_TIME_H_

#include <cstdint>

#include "soma/config.h"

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
#endif

        /// @brief Scheduler-based timestamp for elapsed intervals and deadlines.
        class Stamp
        {
        public:
            Stamp( void ) = default;

            static Stamp now( void );
            static Stamp after_ms( uint64_t duration_ms );

            uint64_t elapsed_ms( void ) const;
            uint64_t remaining_ms( void ) const;
            bool passed( void ) const;
            uint64_t elapsed_since_ms( const Stamp& earlier ) const;

            uint64_t timestamp_ms( void ) const;

            bool operator<( const Stamp& rhs ) const;
            bool operator>( const Stamp& rhs ) const;
            bool operator==( const Stamp& rhs ) const;
            bool operator!=( const Stamp& rhs ) const;

        private:
            explicit Stamp( uint64_t timestamp_ms );

            uint64_t m_timestamp_ms { 0u };
        };

        inline Stamp::Stamp( uint64_t timestamp_ms )
            : m_timestamp_ms( timestamp_ms )
        {
            // intentionally empty
        }

        inline uint64_t Stamp::timestamp_ms( void ) const
        {
            return m_timestamp_ms;
        }

        inline bool Stamp::operator==( const Stamp& rhs ) const
        {
            return m_timestamp_ms == rhs.m_timestamp_ms;
        }

        inline bool Stamp::operator!=( const Stamp& rhs ) const
        {
            return m_timestamp_ms != rhs.m_timestamp_ms;
        }
    } // namespace Time
} // namespace SOMA

#endif // SOMA_TIME_H_
