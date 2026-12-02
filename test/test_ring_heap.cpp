// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "gtest/gtest.h"
#include "soma/runtime/ring_heap.h"
#include "test_common.h"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <vector>

using namespace SOMA;

namespace
{
    struct alignas( std::max_align_t ) Region_header_size
    {
        void* next;
        size_t capacity_B;
        size_t offset_B;
    };

    alignas( std::max_align_t ) uint8_t first[512];
    alignas( std::max_align_t ) uint8_t second[256];
    alignas( std::max_align_t ) uint8_t third[1024];
    Array<uint8_t> regions[] { { Array<uint8_t>{ first } },
                                    { Array<uint8_t>{ second } },
                                    { Array<uint8_t>{ third } } };
}

TEST( ring_heap_invalid, rejects_bad_regions )
{
    EXPECT_EXIT( Ring_heap{ Array<const Array<uint8_t>>{} }, ::testing::ExitedWithCode( 1 ), "PANIC" );
    EXPECT_EXIT( ([&]() { uint8_t bytes[8]; Array<uint8_t> r[]{ { Array<uint8_t>{ bytes } } };
                   Ring_heap{ Array<const Array<uint8_t>>{ r } }; }()), ::testing::ExitedWithCode( 1 ), "PANIC" );
    EXPECT_EXIT( ([&]() { alignas( std::max_align_t ) uint8_t bytes[512];
                   Array<uint8_t> r[]{ { Array<uint8_t>{ bytes, 256u } }, { Array<uint8_t>{ bytes + 128u, 256u } } };
                   Ring_heap{ Array<const Array<uint8_t>>{ r } }; }()), ::testing::ExitedWithCode( 1 ), "PANIC" );
    EXPECT_EXIT( ([&]() { Array<uint8_t> r[]{ { Array<uint8_t>{reinterpret_cast<uint8_t*>(UINTPTR_MAX - 31u), 64u} } };
                   Ring_heap{ Array<const Array<uint8_t>>{ r } }; }()), ::testing::ExitedWithCode( 1 ), "PANIC" );
}

TEST( ring_heap_invalid, rejects_misaligned_deallocation )
{
    EXPECT_EXIT( ([&]() {
        alignas( std::max_align_t ) uint8_t bytes[512] {};
        Array<uint8_t> region[] { { Array<uint8_t>{ bytes } } };
        Ring_heap heap { Array<const Array<uint8_t>>{ region } };
        heap.deallocate( bytes + 1u );
    }()), ::testing::ExitedWithCode( 1 ), "PANIC" );
}

TEST( ring_heap, allocation_order_boundaries_and_statistics )
{
    Ring_heap heap { Array<const Array<uint8_t>>{ regions } };
    auto initial = heap.statistics();
    const size_t first_capacity_B = sizeof( first ) - sizeof( Region_header_size );
    const size_t second_capacity_B = sizeof( second ) - sizeof( Region_header_size );
    const size_t third_capacity_B = sizeof( third ) - sizeof( Region_header_size );
    EXPECT_EQ( initial.capacity_B, first_capacity_B + second_capacity_B + third_capacity_B );
    EXPECT_EQ( heap.allocate( 0 ), nullptr );
    EXPECT_EQ( heap.allocate( SIZE_MAX ), nullptr );
    EXPECT_EQ( heap.statistics().failed_allocation_count, 2u );

    void* a = heap.allocate( 1 );
    ASSERT_NE( a, nullptr );
    EXPECT_EQ( reinterpret_cast<uintptr_t>( a ) % alignof( std::max_align_t ), 0u );
    auto one = heap.statistics();
    const size_t block = one.occupied_B;
    ASSERT_GT( block, 1u );
    void* b = heap.allocate( 1 );
    void* c = heap.allocate( 1 );
    ASSERT_NE( b, nullptr );
    ASSERT_NE( c, nullptr );
    EXPECT_EQ( heap.statistics().occupied_B, 3u * block );
    heap.deallocate( b );
    EXPECT_EQ( heap.statistics().occupied_B, 3u * block );
    heap.deallocate( a );
    EXPECT_EQ( heap.statistics().occupied_B, block );
    heap.deallocate( c );
    heap.deallocate( nullptr );
    EXPECT_EQ( heap.statistics().occupied_B, 0u );
    EXPECT_EQ( heap.statistics().peak_occupied_B, 3u * block );

    // The next region cannot fit this request, although the third could.
    auto before = heap.statistics();
    EXPECT_EQ( heap.allocate( 600 ), nullptr );
    auto after = heap.statistics();
    EXPECT_EQ( after.occupied_B, before.occupied_B );
    EXPECT_EQ( after.failed_allocation_count, before.failed_allocation_count + 1u );

    // Exact fits fill the entire logical ring, including the prefix behind
    // the cursor. A full cursor equals the oldest header.
    const size_t header = block - alignof( std::max_align_t );
    void* x = heap.allocate( first_capacity_B - 3u * block - header );
    void* y = heap.allocate( second_capacity_B - header );
    void* z = heap.allocate( third_capacity_B - header );
    void* w = heap.allocate( 3u * block - header );
    ASSERT_NE( x, nullptr );
    ASSERT_NE( y, nullptr );
    ASSERT_NE( z, nullptr );
    ASSERT_NE( w, nullptr );
    EXPECT_EQ( heap.statistics().occupied_B, initial.capacity_B );
    heap.deallocate( y );
    EXPECT_EQ( heap.allocate( 1 ), nullptr );
    heap.deallocate( x );
    EXPECT_NE( heap.statistics().occupied_B, initial.capacity_B );
    heap.deallocate( z );
    heap.deallocate( w );
    EXPECT_EQ( heap.statistics().occupied_B, 0u );

    // Fill each remaining region, exercise transitions and preserve payloads.
    std::vector<void*> blocks;
    while( void* p = heap.allocate( 1 ) )
    {
        std::memset( p, 0x5a, 1 );
        blocks.push_back( p );
    }
    ASSERT_FALSE( blocks.empty() );
    EXPECT_GT( heap.statistics().occupied_B, blocks.size() );
    for( void* p: blocks )
    {
        EXPECT_EQ( *static_cast<uint8_t*>( p ), 0x5a );
    }
    for( auto it = blocks.rbegin(); it != blocks.rend(); ++it )
    {
        heap.deallocate( *it );
    }
    EXPECT_EQ( heap.statistics().occupied_B, 0u );

    // Interleave the supported ISR critical-section path with task operations.
    set_ISR_context( true );
    void* isr_block = heap.allocate( 17 );
    auto isr_stats = heap.statistics();
    set_ISR_context( false );
    ASSERT_NE( isr_block, nullptr );
    EXPECT_GT( isr_stats.occupied_B, 17u );
    void* task_block = heap.allocate( 23 );
    ASSERT_NE( task_block, nullptr );
    set_ISR_context( true );
    heap.deallocate( task_block );
    set_ISR_context( false );
    heap.deallocate( isr_block );

    // Repeated circuits with arbitrary release order.
    struct Block
    {
        uint8_t* pointer;
        size_t size;
        uint8_t value;
    };
    std::vector<Block> live;
    uint32_t rng = 0x12345678u;
    for( size_t step = 0; step < 4000; ++step )
    {
        rng = rng * 1664525u + 1013904223u;
        if( ( live.empty() == false ) && ( ( rng % 3u == 0u ) || ( live.size() > 24u ) ) )
        {
            const size_t i = rng % live.size();
            heap.deallocate( live[i].pointer );
            live.erase( live.begin() + i );
        }
        else
        {
            const size_t size = 1u + ( rng % 90u );
            auto p = static_cast<uint8_t*>( heap.allocate( size ) );
            if( p != nullptr )
            {
                EXPECT_EQ( reinterpret_cast<uintptr_t>( p ) % alignof( std::max_align_t ), 0u );
                for( const auto& old: live )
                {
                    const uintptr_t x = reinterpret_cast<uintptr_t>( p );
                    const uintptr_t y = reinterpret_cast<uintptr_t>( old.pointer );
                    EXPECT_TRUE( x + size <= y || y + old.size <= x );
                }
                const uint8_t value = static_cast<uint8_t>( step );
                std::memset( p, value, size );
                live.push_back( { p, size, value } );
            }
        }
        for( const auto& b: live )
        {
            for( size_t i = 0u; i < b.size; ++i )
            {
                ASSERT_EQ( b.pointer[i], b.value );
            }
        }
        auto stats = heap.statistics();
        EXPECT_LE( stats.occupied_B, stats.capacity_B );
        EXPECT_GE( stats.peak_occupied_B, stats.occupied_B );
    }
    for( const auto& b: live )
    {
        heap.deallocate( b.pointer );
    }
    EXPECT_EQ( heap.statistics().occupied_B, 0u );
}

TEST( ring_heap, independent_instances_and_const_statistics )
{
    alignas( std::max_align_t ) uint8_t first_storage[512] {};
    alignas( std::max_align_t ) uint8_t second_storage[512] {};
    Array<uint8_t> first_region[] { { Array<uint8_t>{ first_storage } } };
    Array<uint8_t> second_region[] { { Array<uint8_t>{ second_storage } } };
    Ring_heap first_heap { Array<const Array<uint8_t>>{ first_region } };
    Ring_heap second_heap { Array<const Array<uint8_t>>{ second_region } };
    const Ring_heap& read_only = first_heap;

    void* p_first = first_heap.allocate( 17u );
    void* p_second = second_heap.allocate( 23u );
    ASSERT_NE( p_first, nullptr );
    ASSERT_NE( p_second, nullptr );
    EXPECT_GT( read_only.statistics().occupied_B, 17u );
    const size_t second_occupied_B = second_heap.statistics().occupied_B;
    EXPECT_GT( second_occupied_B, 23u );

    first_heap.deallocate( p_first );
    EXPECT_EQ( read_only.statistics().occupied_B, 0u );
    EXPECT_EQ( second_heap.statistics().occupied_B, second_occupied_B );
    second_heap.deallocate( p_second );
}

TEST( ring_heap, accounts_for_skipped_tails_and_release_order )
{
    alignas( std::max_align_t ) uint8_t first_storage[512] {};
    alignas( std::max_align_t ) uint8_t second_storage[512] {};
    Array<uint8_t> regions[] { { Array<uint8_t>{ first_storage } },
                                   { Array<uint8_t>{ second_storage } } };
    Ring_heap heap { Array<const Array<uint8_t>>{ regions } };
    void* p_first = heap.allocate( 1u );
    ASSERT_NE( p_first, nullptr );
    const size_t block_B = heap.statistics().occupied_B;
    const size_t header_B = block_B - alignof( std::max_align_t );
    const size_t region_capacity_B = sizeof( first_storage ) - sizeof( Region_header_size );
    void* p_middle = heap.allocate( region_capacity_B - 2u * block_B - header_B );
    ASSERT_NE( p_middle, nullptr );
    void* p_last = heap.allocate( block_B );
    ASSERT_NE( p_last, nullptr );
    const size_t occupied_B = region_capacity_B + header_B + block_B;
    EXPECT_EQ( heap.statistics().occupied_B, occupied_B );

    heap.deallocate( p_middle );
    EXPECT_EQ( heap.statistics().occupied_B, occupied_B );
    heap.deallocate( p_last );
    EXPECT_EQ( heap.statistics().occupied_B, occupied_B );
    heap.deallocate( p_first );
    EXPECT_EQ( heap.statistics().occupied_B, 0u );
    EXPECT_EQ( heap.statistics().peak_occupied_B, occupied_B );
}

TEST( ring_heap, preserves_peaks_and_rejects_wrap_past_oldest )
{
    alignas( std::max_align_t ) uint8_t storage[512] {};
    Array<uint8_t> region[] { { Array<uint8_t>{ storage } } };
    Ring_heap heap { Array<const Array<uint8_t>>{ region } };

    void* first = heap.allocate( 1u );
    ASSERT_NE( first, nullptr );
    const size_t alignment_B = alignof( std::max_align_t );
    const size_t block_B = heap.statistics().occupied_B;
    const size_t header_B = block_B - alignment_B;
    void* second = heap.allocate( heap.statistics().capacity_B - alignment_B - block_B - header_B );
    ASSERT_NE( second, nullptr );
    const auto peak = heap.statistics();

    heap.deallocate( first );
    const auto before_failure = heap.statistics();
    // The block fits in total free space, but its skipped tail would cross
    // the oldest allocation.
    EXPECT_EQ( heap.allocate( 2u * alignment_B ), nullptr );
    const auto after_failure = heap.statistics();
    EXPECT_EQ( after_failure.occupied_B, before_failure.occupied_B );
    EXPECT_EQ( after_failure.failed_allocation_count, before_failure.failed_allocation_count + 1u );

    heap.deallocate( second );
    void* wrapped = heap.allocate( 2u * alignment_B );
    ASSERT_NE( wrapped, nullptr );
    const auto after_wrap = heap.statistics();
    EXPECT_EQ( after_wrap.peak_occupied_B, peak.peak_occupied_B );
    heap.deallocate( wrapped );
}

TEST( ring_heap, unaligned_region_exact_fit_wraps_when_empty )
{
    const size_t alignment_B = alignof( std::max_align_t );
    alignas( std::max_align_t ) uint8_t storage[513] {};
    Array<uint8_t> region[] { { Array<uint8_t>{ storage + 1u, 512u } } };
    Ring_heap heap { Array<const Array<uint8_t>>{ region } };
    const auto initial = heap.statistics();
    EXPECT_EQ( initial.capacity_B, 512u - alignment_B - sizeof( Region_header_size ) );

    void* p = heap.allocate( 1u );
    ASSERT_NE( p, nullptr );
    EXPECT_EQ( reinterpret_cast<uintptr_t>( p ) % alignment_B, 0u );
    const size_t block_B = heap.statistics().occupied_B;
    const size_t header_B = block_B - alignment_B;
    heap.deallocate( p );

    // An empty ring wraps even when the skipped tail and block exceed capacity.
    p = heap.allocate( initial.capacity_B - header_B );
    ASSERT_NE( p, nullptr );
    EXPECT_EQ( heap.statistics().occupied_B, initial.capacity_B );
    EXPECT_EQ( heap.allocate( 1u ), nullptr );
    heap.deallocate( p );
    EXPECT_EQ( heap.statistics().occupied_B, 0u );
}

TEST( ring_heap, exposed_lifecycle )
{
    EXPECT_EQ( Ring_heap::get_exposed(), nullptr );
    {
        Ring_heap heap { Array<const Array<uint8_t>>{ regions } };
        heap.expose();
        heap.expose();
        EXPECT_EQ( Ring_heap::get_exposed(), &heap );
        heap.hide();
        EXPECT_EQ( Ring_heap::get_exposed(), nullptr );
        heap.expose();
    }
    EXPECT_EQ( Ring_heap::get_exposed(), nullptr );
}

TEST( ring_heap_invalid, rejects_exposure_replacement )
{
    EXPECT_EXIT( ([]() {
        alignas( std::max_align_t ) uint8_t a[256] {}, b[256] {};
        Array<uint8_t> first[] { { Array<uint8_t>{ a } } };
        Array<uint8_t> second[] { { Array<uint8_t>{ b } } };
        Ring_heap heap_a { Array<const Array<uint8_t>>{ first } };
        Ring_heap heap_b { Array<const Array<uint8_t>>{ second } };
        heap_a.expose();
        heap_b.expose();
    }()), ::testing::ExitedWithCode( 1 ), "PANIC" );

}

TEST( ring_heap, hide_with_live_allocation )
{
    alignas( std::max_align_t ) uint8_t bytes[256] {};
    Array<uint8_t> regions[] { { Array<uint8_t>{ bytes } } };
    Ring_heap heap { Array<const Array<uint8_t>>{ regions } };
    heap.expose();
    void* block = heap.allocate( 1u );
    ASSERT_NE( block, nullptr );
    heap.hide();
    EXPECT_EQ( Ring_heap::get_exposed(), nullptr );
    heap.deallocate( block );
}

TEST( ring_heap, destruction_with_live_allocation_clears_exposure )
{
    alignas( std::max_align_t ) uint8_t bytes[256] {};
    Array<uint8_t> regions[] { { Array<uint8_t>{ bytes } } };
    {
        Ring_heap heap { Array<const Array<uint8_t>>{ regions } };
        heap.expose();
        ASSERT_NE( heap.allocate( 1u ), nullptr );
    }
    EXPECT_EQ( Ring_heap::get_exposed(), nullptr );
}

TEST( ring_heap, region_views_can_be_discarded_after_construction )
{
    alignas( std::max_align_t ) uint8_t storage[256] {};
    Ring_heap heap { Array<Array<uint8_t>, 1u>{ Array<uint8_t>{ storage } } };
    void* block = heap.allocate( 64u );
    ASSERT_NE( block, nullptr );
    std::memset( block, 0xa5, 64u );
    EXPECT_EQ( static_cast<uint8_t*>( block )[63], 0xa5 );
    heap.deallocate( block );
}

TEST( ring_heap_invalid, rejects_region_header_overlapping_views )
{
    EXPECT_EXIT( ([]() {
        alignas( std::max_align_t ) uint8_t storage[512] {};
        auto* views = new( storage ) Array<uint8_t>{ storage, sizeof( storage ) };
        Ring_heap heap { Array<const Array<uint8_t>>{ views, 1u } };
    }()), ::testing::ExitedWithCode( 1 ), "PANIC" );
}
