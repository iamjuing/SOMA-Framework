// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef SOMA_QUEUE_PROFILE_RECORD_H
#define SOMA_QUEUE_PROFILE_RECORD_H

#include <atomic>

#include "soma/i_object_enumerator.h"
#include "soma/text/string_view.h"

namespace SOMA
{

    class Queue_profile_record: public I_object_enumerator<Queue_profile_record>
    {
    public:
        Queue_profile_record( String_view name,
                              size_t item_size_B,
                              size_t capacity );

        String_view name( void ) const;
        size_t peak_cnt( void ) const;
        size_t capacity( void ) const;
        size_t item_size_B( void ) const;

        void record_peak( size_t items_cnt );
        void record_peak_serialized( size_t items_cnt );

    private:
        static_assert( std::atomic_size_t::is_always_lock_free,
                       "Queue profiling requires lock-free size_t atomics" );

        std::atomic_size_t m_peak_items_cnt { 0u };

        String_view m_name;
        const size_t mc_item_size_B;
        const size_t mc_capacity;
    };

    inline Queue_profile_record::Queue_profile_record( String_view name,
                                                       size_t item_size_B,
                                                       size_t capacity )
        : m_name( name ),
          mc_item_size_B( item_size_B ),
          mc_capacity( capacity )
    {
        // intentionally empty
    }

    inline String_view Queue_profile_record::name( void ) const
    {
        return m_name;
    }

    inline size_t Queue_profile_record::peak_cnt( void ) const
    {
        return m_peak_items_cnt.load( std::memory_order_relaxed );
    }

    inline size_t Queue_profile_record::capacity( void ) const
    {
        return mc_capacity;
    }

    inline size_t Queue_profile_record::item_size_B( void ) const
    {
        return mc_item_size_B;
    }

    inline void Queue_profile_record::record_peak_serialized( size_t items_cnt )
    {
        if( items_cnt > m_peak_items_cnt.load( std::memory_order_relaxed ) )
        {
            m_peak_items_cnt.store( items_cnt, std::memory_order_relaxed );
        }
    }

    inline void Queue_profile_record::record_peak( size_t items_cnt )
    {
        size_t peak = m_peak_items_cnt.load( std::memory_order_relaxed );

        while( ( peak < items_cnt ) &&
               m_peak_items_cnt.compare_exchange_weak( peak, items_cnt, std::memory_order_relaxed ) == false )
        {
            // intentionally empty
        }
    }
} // namespace SOMA

#endif // SOMA_QUEUE_PROFILE_RECORD_H
