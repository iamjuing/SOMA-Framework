// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef SOMA_TIME_STAMP_H_
#define SOMA_TIME_STAMP_H_

#include <cstdint>

namespace SOMA
{
    namespace Time
    {

        /// @brief Scheduler-based timestamp for elapsed intervals and deadlines.
        class Stamp
        {
        public:
            Stamp( void ) = default;

            static Stamp now( void );
            [[nodiscard]] static Stamp now_plus_ms( uint64_t delta_ms );
            [[nodiscard]] static Stamp advanced_from_ms( Stamp base_ts,
                                                         uint64_t delta_ms );

            bool passed( void ) const;

            void advance_by_ms( uint64_t delta_ms );

            uint64_t time_elapsed_ms( void ) const;
            uint64_t time_remaining_ms( void ) const;
            uint64_t time_elapsed_since_ms( const Stamp& earlier_ts ) const;
            uint64_t time_ms( void ) const;

            bool operator<( const Stamp& rhs_ts ) const;
            bool operator<=( const Stamp& rhs_ts ) const;
            bool operator>( const Stamp& rhs_ts ) const;
            bool operator>=( const Stamp& rhs_ts ) const;
            bool operator==( const Stamp& rhs_ts ) const;
            bool operator!=( const Stamp& rhs_ts ) const;

        private:
            explicit Stamp( uint64_t timestamp_ms );

            uint64_t m_timestamp_ms { 0u };
        };

        inline Stamp::Stamp( uint64_t timestamp_ms )
            : m_timestamp_ms( timestamp_ms )
        {
            // intentionally empty
        }

        inline uint64_t Stamp::time_ms( void ) const
        {
            return m_timestamp_ms;
        }

        inline bool Stamp::operator==( const Stamp& rhs_ts ) const
        {
            return time_ms() == rhs_ts.time_ms();
        }

        inline bool Stamp::operator!=( const Stamp& rhs_ts ) const
        {
            return !( *this == rhs_ts );
        }
    } // namespace Time
} // namespace SOMA

#endif // SOMA_TIME_STAMP_H_
