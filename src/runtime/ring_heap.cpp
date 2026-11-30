// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include <cstddef>
#include <cstdint>
#include <new>

#include "soma/runtime/critical_section.h"
#include "soma/runtime/ring_heap.h"

namespace SOMA
{
    namespace
    {
        constexpr size_t c_alignment_B = alignof( std::max_align_t );
        constexpr uintptr_t c_alignment_mask = static_cast<uintptr_t>( c_alignment_B ) - 1u;
        static_assert( ( c_alignment_B & ( c_alignment_B - 1u ) ) == 0u,
                       "Ring heap alignment must be a power of two" );

        uintptr_t aligned_start( const Array<uint8_t>& region )
        {
            return ( reinterpret_cast<uintptr_t>( region.storage() ) + c_alignment_mask ) & ~c_alignment_mask;
        }

        uintptr_t aligned_end( const Array<uint8_t>& region )
        {
            return ( reinterpret_cast<uintptr_t>( region.storage() ) + region.size() ) & ~c_alignment_mask;
        }
    }

    Ring_heap* Ring_heap::mp_exposed = nullptr;

    Ring_heap::Ring_heap( Array<const Array<uint8_t>> regions )
    {
        static_assert( sizeof( Header_t ) % c_alignment_B == 0u, "Allocation header alignment" );
        static_assert( sizeof( Region_t ) % c_alignment_B == 0u, "Region header alignment" );
        ASSERT( regions.size() > 0u );
        ASSERT( regions.size() <= SIZE_MAX / sizeof( Array<uint8_t> ) );
        const uintptr_t views_start = reinterpret_cast<uintptr_t>( regions.storage() );
        const size_t views_size_B = regions.size() * sizeof( Array<uint8_t> );
        ASSERT( views_size_B <= UINTPTR_MAX - views_start );
        const uintptr_t views_end = views_start + views_size_B;
        size_t total_B = 0u;

        // Validate every region before placing any metadata into user storage.
        for( size_t i = 0u; i < regions.size(); ++i )
        {
            const Array<uint8_t>& region = regions[i];
            const uintptr_t start = reinterpret_cast<uintptr_t>( region.storage() );
            const size_t size_B = region.size();
            ASSERT( ( start != 0u ) && ( size_B <= UINTPTR_MAX - start ) );
            const uintptr_t end = start + size_B;
            ASSERT( start <= UINTPTR_MAX - c_alignment_mask );
            const uintptr_t first = aligned_start( region );
            const uintptr_t last = aligned_end( region );
            ASSERT( last >= first );
            const size_t aligned_size_B = static_cast<size_t>( last - first );
            ASSERT( aligned_size_B >= sizeof( Region_t ) + sizeof( Header_t ) + c_alignment_B );
            const size_t capacity_B = aligned_size_B - sizeof( Region_t );
            ASSERT( capacity_B <= SIZE_MAX - total_B );
            ASSERT( ( first + sizeof( Region_t ) <= views_start ) || ( first >= views_end ) );

            for( size_t j = 0u; j < i; ++j )
            {
                const uintptr_t other_start = reinterpret_cast<uintptr_t>( regions[j].storage() );
                const uintptr_t other_end = other_start + regions[j].size();
                ASSERT( ( end <= other_start ) || ( start >= other_end ) );
            }
            total_B += capacity_B;
        }

        Region_t* first_region = nullptr;
        Region_t* previous = nullptr;
        size_t offset_B = 0u;
        for( size_t i = 0u; i < regions.size(); ++i )
        {
            const uintptr_t first = aligned_start( regions[i] );
            const size_t capacity_B = static_cast<size_t>( aligned_end( regions[i] ) - first ) - sizeof( Region_t );
            Region_t* current = new( reinterpret_cast<void*>( first ) ) Region_t { nullptr, capacity_B, offset_B };
            if( previous != nullptr )
            {
                previous->p_next = current;
            }
            else
            {
                first_region = current;
            }
            previous = current;
            offset_B += capacity_B;
        }
        previous->p_next = first_region;
        mp_cursor_region = first_region;
        m_statistics.capacity_B = total_B;
    }

    Ring_heap::~Ring_heap()
    {
        if( mp_exposed == this )
        {
            mp_exposed = nullptr;
        }
    }

    void Ring_heap::expose( void )
    {
        ASSERT( ( mp_exposed == nullptr ) || ( mp_exposed == this ) );
        mp_exposed = this;
    }

    void Ring_heap::hide( void )
    {
        if( mp_exposed == this )
        {
            mp_exposed = nullptr;
        }
    }

    Ring_heap* Ring_heap::get_exposed( void )
    {
        return mp_exposed;
    }

    void* Ring_heap::allocate( size_t size_B )
    {
        void* rv_p_allocation = nullptr;
        size_t block_B = 0u;

        // Size arithmetic does not need to hold off tasks or interrupts.
        if( ( size_B > 0u ) && ( size_B <= SIZE_MAX - sizeof( Header_t ) - ( c_alignment_B - 1u ) ) )
        {
            block_B = ( size_B + sizeof( Header_t ) + c_alignment_B - 1u ) & ~( c_alignment_B - 1u );
        }

        Critical_section_guard critical_section;

        const size_t available_B = m_statistics.capacity_B - m_statistics.occupied_B;

        if( ( block_B != 0u ) && ( block_B <= available_B ) )
        {
            size_t offset_B = m_cursor_offset_B;
            size_t skipped_B = 0u;
            Region_t* p_region = mp_cursor_region;

            const size_t tail_B = p_region->capacity_B - offset_B;
            bool fits = true;

            if( block_B > tail_B )
            {
                skipped_B = tail_B;
                p_region = p_region->p_next;
                offset_B = 0u;
                fits = ( block_B <= p_region->capacity_B ) &&
                       ( ( mp_oldest == nullptr ) || ( skipped_B <= available_B - block_B ) );
            }

            if( fits )
            {
                Header_t* p_header = new( reinterpret_cast<void*>( reinterpret_cast<uintptr_t>( p_region ) + sizeof( Region_t ) + offset_B ) )
                                     Header_t { mp_newest, nullptr, p_region->offset_B + offset_B };

                if( mp_newest != nullptr )
                {
                    mp_newest->p_next = p_header;
                    m_statistics.occupied_B += skipped_B + block_B;
                }
                else
                {
                    mp_oldest = p_header;
                    m_statistics.occupied_B = block_B;
                }

                mp_newest = p_header;
                offset_B += block_B;

                if( offset_B == p_region->capacity_B )
                {
                    p_region = p_region->p_next;
                    offset_B = 0u;
                }

                mp_cursor_region = p_region;
                m_cursor_offset_B = offset_B;
                if( m_statistics.occupied_B > m_statistics.peak_occupied_B )
                {
                    m_statistics.peak_occupied_B = m_statistics.occupied_B;
                }
                rv_p_allocation = p_header + 1;
            }
        }

        if( rv_p_allocation == nullptr )
        {
            ++m_statistics.failed_allocation_count;
        }

        return rv_p_allocation;
    }

    void Ring_heap::deallocate( void* p_allocation )
    {
        if( p_allocation != nullptr )
        {
            ASSERT( reinterpret_cast<uintptr_t>( p_allocation ) % c_alignment_B == 0u );

            Critical_section_guard critical_section;
            Header_t* p_header = static_cast<Header_t*>( p_allocation ) - 1;
            Header_t* const p_previous = p_header->p_previous;
            Header_t* const p_next = p_header->p_next;

            if( p_previous != nullptr )
            {
                p_previous->p_next = p_next;
            }
            else
            {
                mp_oldest = p_next;

                if( p_next == nullptr )
                {
                    m_statistics.occupied_B = 0u;
                }
                else
                {
                    const size_t cursor_B = mp_cursor_region->offset_B + m_cursor_offset_B;
                    const size_t start_B = p_next->position_B;

                    m_statistics.occupied_B = ( cursor_B > start_B ) ? cursor_B - start_B :
                                              m_statistics.capacity_B - ( start_B - cursor_B );
                }
            }

            if( p_next != nullptr )
            {
                p_next->p_previous = p_previous;
            }
            else
            {
                mp_newest = p_previous;
            }

            p_header->~Header_t();
        }
    }

    Ring_heap::Statistics_t Ring_heap::statistics( void ) const
    {
        Critical_section_guard critical_section;

        return m_statistics;
    }
} // namespace SOMA
