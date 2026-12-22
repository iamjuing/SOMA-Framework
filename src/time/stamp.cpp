// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "soma/time/stamp.h"

#include <limits>

#include "soma/time.h"

namespace SOMA
{
    namespace Time
    {
        uint64_t Stamp::time_elapsed_since_ms( const Stamp& earlier_ts ) const
        {
            const uint64_t earlier_ms = earlier_ts.time_ms();

            return time_ms() >= earlier_ms ? time_ms() - earlier_ms : 0u;
        }

        uint64_t Stamp::time_elapsed_ms( void ) const
        {
            return Stamp::now().time_elapsed_since_ms( *this );
        }

        uint64_t Stamp::time_remaining_ms( void ) const
        {
            return time_elapsed_since_ms( Stamp::now() );
        }

        bool Stamp::operator<( const Stamp& rhs_ts ) const
        {
            return time_ms() < rhs_ts.time_ms();
        }

        bool Stamp::operator<=( const Stamp& rhs_ts ) const
        {
            return time_ms() <= rhs_ts.time_ms();
        }

        bool Stamp::operator>( const Stamp& rhs_ts ) const
        {
            return rhs_ts < *this;
        }

        bool Stamp::operator>=( const Stamp& rhs_ts ) const
        {
            return rhs_ts <= *this;
        }

        bool Stamp::passed( void ) const
        {
            return uptime_ms() >= time_ms();
        }

        Stamp Stamp::now( void )
        {
            return Stamp { uptime_ms() };
        }

        Stamp Stamp::now_plus_ms( uint64_t delta_ms )
        {
            return advanced_from_ms( now(), delta_ms );
        }

        Stamp Stamp::advanced_from_ms( Stamp base_ts,
                                       uint64_t delta_ms )
        {
            base_ts.advance_by_ms( delta_ms );

            return base_ts;
        }

        void Stamp::advance_by_ms( uint64_t delta_ms )
        {
            const uint64_t current_ms = time_ms();
            const uint64_t max_ms = std::numeric_limits<uint64_t>::max();

            m_timestamp_ms = delta_ms > max_ms - current_ms ? max_ms : current_ms + delta_ms;
        }
    } // namespace Time
} // namespace SOMA
