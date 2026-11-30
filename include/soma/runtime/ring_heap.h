// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef SOMA_RING_HEAP_H_
#define SOMA_RING_HEAP_H_

#include <cstddef>
#include <cstdint>

#include "soma/array.h"

namespace SOMA
{
    class Ring_heap
    {
    public:
        struct Statistics_t
        {
            size_t capacity_B;
            size_t occupied_B;
            size_t peak_occupied_B;
            size_t failed_allocation_count;
        };

        explicit Ring_heap( Array<const Array<uint8_t>> regions );

        ~Ring_heap();

        Ring_heap( const Ring_heap& ) = delete;
        Ring_heap& operator=( const Ring_heap& ) = delete;
        Ring_heap( Ring_heap&& ) = delete;
        Ring_heap& operator=( Ring_heap&& ) = delete;

        // Change exposure only when no other context accesses the heap.
        // Stop all users before hiding; the heap must outlive its clients.
        void expose( void );
        void hide( void );
        static Ring_heap* get_exposed( void );

        void* allocate( size_t size_B );
        void deallocate( void* p_allocation );
        Statistics_t statistics( void ) const;

    private:
        struct alignas( std::max_align_t ) Region_t
        {
            Region_t* p_next;
            size_t capacity_B;
            size_t offset_B;
        };

        struct alignas( std::max_align_t ) Header_t
        {
            Header_t* p_previous;
            Header_t* p_next;
            size_t position_B;
        };

        static Ring_heap* mp_exposed;
        Statistics_t m_statistics {};
        Region_t* mp_cursor_region = nullptr;
        size_t m_cursor_offset_B = 0u;
        Header_t* mp_oldest = nullptr;
        Header_t* mp_newest = nullptr;
    };
} // namespace SOMA

#endif // SOMA_RING_HEAP_H_
