// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "test_common.h"
#include "mock_observer.h"
#include "soma/containers/queue_endless_mpsc.h"
#include "soma/containers/i_bounded_queue.h"
#include <type_traits>

using namespace SOMA;

static_assert( std::is_convertible_v<Queue_endless_MPSC<int>*, I_queue<int>*> );
static_assert( !std::is_convertible_v<Queue_endless_MPSC<int>*, I_bounded_queue<int>*> );

TEST( queue_endless_mpsc, fifo_buffers_and_shared_heap )
{
    alignas( std::max_align_t ) uint8_t a[256] {}, b[512] {};
    Array<uint8_t> regions[] { { Array<uint8_t>{ a } }, { Array<uint8_t>{ b } } };
    Ring_heap heap { Array<const Array<uint8_t>>{ regions } };
    {
        Queue_endless_MPSC<int> first { heap };
        Queue_endless_MPSC<int> second { heap };
        int items[] { 1, 2, 3, 4, 5 };
        EXPECT_EQ( first.push( Buffer_view<int>{ Array<int>{ items } } ), 5u );
        EXPECT_TRUE( second.push( 9 ) );
        Buffer<int, 3> out;
        EXPECT_EQ( first.pop( out ), 3u );
        EXPECT_EQ( out.view_items()[0], 1 );
        EXPECT_EQ( out.view_items()[1], 2 );
        EXPECT_EQ( out.view_items()[2], 3 );
        int value = 0;
        EXPECT_TRUE( first.pop( value ) );
        EXPECT_EQ( value, 4 );
        EXPECT_TRUE( first.pop( value ) );
        EXPECT_EQ( value, 5 );
        EXPECT_FALSE( first.pop( value ) );
        EXPECT_GT( heap.statistics().occupied_B, 0u );
    }
    EXPECT_EQ( heap.statistics().occupied_B, 0u );
}

TEST( queue_endless_mpsc, transition_signals )
{
    alignas( std::max_align_t ) uint8_t bytes[512] {};
    Array<uint8_t> regions[] { { Array<uint8_t>{ bytes } } };
    Ring_heap heap { Array<const Array<uint8_t>>{ regions } };
    Queue_endless_MPSC<int> queue { heap };
    Mock_observer available { queue.items_available_signal() };
    Mock_observer empty { queue.queue_empty_signal() };
    EXPECT_CALL( available, notified() ).Times( 2 );
    EXPECT_CALL( empty, notified() ).Times( 2 );
    int value = 0;
    EXPECT_FALSE( queue.pop( value ) );
    queue.push( 1 );
    queue.push( 2 );
    EXPECT_TRUE( queue.pop( value ) );
    EXPECT_TRUE( queue.pop( value ) );
    EXPECT_FALSE( queue.pop( value ) );
    queue.push( 3 );
    Buffer<int, 2> out;
    EXPECT_EQ( queue.pop( out ), 1u );
    EXPECT_EQ( queue.pop( out ), 0u );
}

TEST( queue_endless_mpsc, exhaustion_panics )
{
    EXPECT_EXIT( ([]() {
        alignas( std::max_align_t ) uint8_t bytes[128] {};
        Array<uint8_t> regions[] { { Array<uint8_t>{ bytes } } };
        Ring_heap heap { Array<const Array<uint8_t>>{ regions } };
        Queue_endless_MPSC<int> queue { heap };
        for( ;; )
        {
            queue.push( 1 );
        }
    }()), ::testing::ExitedWithCode( 1 ), "PANIC" );
}

namespace
{
    struct Tracked
    {
        static int live;
        int value;
        explicit Tracked( int n = 0 ) : value( n )
        {
            ++live;
        }
        Tracked( const Tracked& other ) : value( other.value )
        {
            ++live;
        }
        Tracked& operator=( const Tracked& other )
        {
            value = other.value;
            return *this;
        }
        ~Tracked()
        {
            --live;
        }
    };
    int Tracked::live = 0;

    struct Reentrant
    {
        static Queue_endless_MPSC<Reentrant>* queue;
        static bool nested;
        int value;
        explicit Reentrant( int n = 0 ) : value( n )
        {
            // intentionally empty
        }
        Reentrant( const Reentrant& other ) : value( other.value )
        {
            if( nested )
            {
                nested = false;
                Reentrant interrupt_item { 99 };
                queue->push( interrupt_item );
            }
        }
        Reentrant& operator=( const Reentrant& ) = default;
    };
    Queue_endless_MPSC<Reentrant>* Reentrant::queue = nullptr;
    bool Reentrant::nested = false;
}

TEST( queue_endless_mpsc, destroys_remaining_objects )
{
    alignas( std::max_align_t ) uint8_t bytes[512] {};
    Array<uint8_t> regions[] { { Array<uint8_t>{ bytes } } };
    Ring_heap heap { Array<const Array<uint8_t>>{ regions } };
    Tracked item { 7 };
    {
        Queue_endless_MPSC<Tracked> queue { heap };
        queue.push( item );
        queue.push( item );
        EXPECT_EQ( Tracked::live, 3 );
        Tracked result;
        EXPECT_TRUE( queue.pop( result ) );
        EXPECT_EQ( result.value, 7 );
        EXPECT_EQ( Tracked::live, 3 );
    }
    EXPECT_EQ( Tracked::live, 1 );
    EXPECT_EQ( heap.statistics().occupied_B, 0u );
}

TEST( queue_endless_mpsc, nested_producer_is_ordered_by_publication )
{
    alignas( std::max_align_t ) uint8_t bytes[512] {};
    Array<uint8_t> regions[] { { Array<uint8_t>{ bytes } } };
    Ring_heap heap { Array<const Array<uint8_t>>{ regions } };
    Queue_endless_MPSC<Reentrant> queue { heap };
    Reentrant::queue = &queue;
    Reentrant::nested = true;
    Reentrant item { 1 }, result;
    queue.push( item );
    EXPECT_TRUE( queue.pop( result ) );
    EXPECT_EQ( result.value, 99 );
    EXPECT_TRUE( queue.pop( result ) );
    EXPECT_EQ( result.value, 1 );
    Reentrant::queue = nullptr;
}

TEST( queue_endless_mpsc, uses_exposed_heap )
{
    alignas( std::max_align_t ) uint8_t bytes[512] {};
    Array<uint8_t> regions[] { { Array<uint8_t>{ bytes } } };
    Ring_heap heap { Array<const Array<uint8_t>>{ regions } };
    heap.expose();
    EXPECT_EQ( Ring_heap::get_exposed(), &heap );
    {
        Queue_endless_MPSC<int> queue;
        EXPECT_TRUE( queue.push( 42 ) );
        EXPECT_GT( heap.statistics().occupied_B, 0u );
        int value = 0;
        EXPECT_TRUE( queue.pop( value ) );
        EXPECT_EQ( value, 42 );
    }
    heap.hide();
    EXPECT_EQ( Ring_heap::get_exposed(), nullptr );
}

TEST( queue_endless_mpsc, requires_exposed_heap_for_default_construction )
{
    EXPECT_EXIT( ([]() {
        Queue_endless_MPSC<int> queue;
    }()), ::testing::ExitedWithCode( 1 ), "PANIC" );
}

TEST( queue_endless_mpsc, profile_tracks_peak_and_has_no_fixed_capacity )
{
    alignas( std::max_align_t ) uint8_t bytes[512] {};
    Array<uint8_t> regions[] { { Array<uint8_t>{ bytes } } };
    Ring_heap heap { Array<const Array<uint8_t>>{ regions } };
    Queue_endless_MPSC<int> queue { "endless_profile", heap };
    EXPECT_EQ( queue.profile().name(), "endless_profile" );
    EXPECT_EQ( queue.profile().capacity(), 0u );
    EXPECT_EQ( queue.profile().item_size_B(), sizeof( int ) );
    EXPECT_EQ( queue.profile().peak_cnt(), 0u );
    int items[] { 1, 2, 3 };
    EXPECT_EQ( queue.push( Buffer_view<int>{ Array<int>{ items } } ), 3u );
    EXPECT_EQ( queue.profile().peak_cnt(), 3u );
    int item = 0;
    EXPECT_TRUE( queue.pop( item ) );
    EXPECT_TRUE( queue.pop( item ) );
    EXPECT_TRUE( queue.push( 4 ) );
    EXPECT_EQ( queue.profile().peak_cnt(), 3u );
}
