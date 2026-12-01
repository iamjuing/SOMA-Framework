// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "test_common.h"

#include "mock_observer.h"
#include "soma/containers/queue_spsc.h"
#include <atomic>
#include <thread>
#include <type_traits>

using namespace SOMA;

static_assert( std::is_convertible_v<Queue_SPSC<int, 4>*, I_queue<int>*> );
static_assert( std::is_convertible_v<Queue_SPSC<int, 4>*, I_bounded_queue<int>*> );
static_assert( std::is_convertible_v<Queue_SPSC<int, 4>*, I_single_producer_queue<int>*> );
static_assert( std::is_convertible_v<Queue_SPSC<int, 4>*, I_single_consumer_queue<int>*> );

TEST( queue_spsc, push_item )
{
    uint8_t item = 0;
    Queue_SPSC<uint8_t, 5> queue;

    EXPECT_TRUE( queue.is_empty() );
    EXPECT_EQ( queue.size(), 0 );
    EXPECT_EQ( queue.profile().capacity(), 5 );

    EXPECT_TRUE( queue.push( 1 ) );
    EXPECT_TRUE( queue.push( 2 ) );
    EXPECT_TRUE( queue.push( 3 ) );
    EXPECT_TRUE( queue.push( 4 ) );
    EXPECT_TRUE( queue.push( 5 ) );
    EXPECT_FALSE( queue.push( 6 ) );

    EXPECT_EQ( queue.profile().capacity(), 5 );

    EXPECT_FALSE( queue.is_empty() );
    EXPECT_EQ( queue.size(), 5 );

    EXPECT_TRUE( queue.pop( item ) );
    EXPECT_EQ( item, 1 );

    EXPECT_TRUE( queue.pop( item ) );
    EXPECT_EQ( item, 2 );

    EXPECT_EQ( queue.size(), 3 );

    EXPECT_TRUE( queue.push( 7 ) );
    EXPECT_TRUE( queue.push( 8 ) );
    EXPECT_FALSE( queue.push( 9 ) );

    EXPECT_EQ( queue.size(), 5 );

    EXPECT_TRUE( queue.pop( item ) );
    EXPECT_EQ( item, 3 );

    EXPECT_TRUE( queue.pop( item ) );
    EXPECT_EQ( item, 4 );

    EXPECT_TRUE( queue.pop( item ) );
    EXPECT_EQ( item, 5 );

    EXPECT_EQ( queue.size(), 2 );

    EXPECT_TRUE( queue.pop( item ) );
    EXPECT_EQ( item, 7 );

    EXPECT_TRUE( queue.pop( item ) );
    EXPECT_EQ( item, 8 );

    EXPECT_FALSE( queue.pop( item ) );

    EXPECT_TRUE( queue.is_empty() );
    EXPECT_EQ( queue.size(), 0 );
}

TEST( queue_spsc, push_buffer )
{
    uint8_t item = 0;
    uint8_t data[] = { 1, 2, 3 };
    Buffer_view<uint8_t> buffer { Array( data ) };

    Queue_SPSC<uint8_t, 5> queue;

    EXPECT_EQ( queue.push( buffer ), 3 );

    EXPECT_EQ( queue.size(), 3 );

    EXPECT_TRUE( queue.pop( item ) );

    EXPECT_EQ( queue.push( buffer ), 3 );

    EXPECT_EQ( queue.size(), 5 );

    EXPECT_TRUE( queue.pop( item ) );

    EXPECT_EQ( queue.push( buffer ), 1 );

    EXPECT_EQ( queue.size(), 5 );
}

TEST( queue_spsc, push_observe )
{
    Queue_SPSC<uint8_t, 5> queue;
    Mock_observer observer( queue.items_available_signal() );

    // **** EXPECTATIONS *********************************************************************************************************

    EXPECT_CALL( observer, notified() )
        .Times( 1 );

    // **** TEST SEQUENCE ********************************************************************************************************

    queue.push( 1 );
    queue.push( 2 );
    queue.push( 3 );
    queue.push( 4 );
    queue.push( 5 );
    queue.push( 6 );
}

TEST( queue_spsc, mixed )
{
    Queue_SPSC<uint8_t, 5> queue;
    Mock_observer observer( queue.items_available_signal() );

    // **** EXPECTATIONS *********************************************************************************************************

    EXPECT_CALL( observer, notified() )
        .Times( 2 );

    // **** TEST SEQUENCE ********************************************************************************************************
    uint8_t item = 0;

    EXPECT_TRUE( queue.push( 1 ) );
    EXPECT_TRUE( queue.push( 2 ) );
    EXPECT_TRUE( queue.push( 3 ) );

    EXPECT_TRUE( queue.pop( item ) );
    EXPECT_EQ( item, 1 );
    EXPECT_TRUE( queue.pop( item ) );
    EXPECT_EQ( item, 2 );

    EXPECT_TRUE( queue.push( 4 ) );
    EXPECT_TRUE( queue.push( 5 ) );
    EXPECT_TRUE( queue.push( 6 ) );

    Buffer<uint8_t, 2> buffer;

    queue.pop( buffer );
    EXPECT_EQ( buffer.size(), 2 );
    EXPECT_BUFFER_EQ( buffer.view_items(), 3, 4 );

    EXPECT_TRUE( queue.pop( item ) );
    EXPECT_EQ( item, 5 );
    EXPECT_TRUE( queue.pop( item ) );
    EXPECT_EQ( item, 6 );

    EXPECT_FALSE( queue.pop( item ) );

    EXPECT_TRUE( queue.push( 1 ) );
    EXPECT_TRUE( queue.push( 2 ) );
    EXPECT_TRUE( queue.push( 3 ) );
    EXPECT_TRUE( queue.push( 4 ) );
    EXPECT_TRUE( queue.push( 5 ) );
    EXPECT_FALSE( queue.push( 6 ) );
    EXPECT_FALSE( queue.push( 7 ) );
}

TEST( queue_spsc, raw_access )
{
    Queue_SPSC<uint8_t, 5> queue;

    EXPECT_TRUE( queue.is_empty() );

    auto free_buffer = queue.get_space();

    free_buffer.insert( 1 );
    free_buffer.insert( 2 );
    free_buffer.insert( 3 );
    free_buffer.insert( 4 );
    free_buffer.insert( 5 );

    queue.place( 5 );
    EXPECT_EQ( queue.size(), 5 );
    EXPECT_FALSE( queue.is_empty() );
    EXPECT_TRUE( queue.is_full() );

    EXPECT_EQ( queue.get_space().space(), 0 );

    EXPECT_BUFFER_EQ( queue.view_items(), 1, 2, 3, 4, 5 );
}

TEST( queue_spsc, direct_placement_signals_when_full )
{
    Queue_SPSC<int, 3> queue;
    Mock_observer full { queue.queue_full_signal() };

    EXPECT_CALL( full, notified() ).Times( 0 );
    auto space = queue.get_space();
    ASSERT_TRUE( space.insert( 1 ) );
    queue.place( 1 );
    ::testing::Mock::VerifyAndClearExpectations( &full );

    EXPECT_CALL( full, notified() ).Times( 1 );
    space = queue.get_space();
    ASSERT_TRUE( space.insert( 2 ) );
    ASSERT_TRUE( space.insert( 3 ) );
    queue.place( 2 );
    EXPECT_TRUE( queue.is_full() );
}

TEST( queue_spsc, empty_signal_on_last_removal )
{
    Queue_SPSC<int, 4> queue;
    Mock_observer empty { queue.queue_empty_signal() };
    int value = 0;

    EXPECT_CALL( empty, notified() ).Times( 1 );
    queue.push( 1 );
    EXPECT_TRUE( queue.pop( value ) );
    ::testing::Mock::VerifyAndClearExpectations( &empty );

    EXPECT_CALL( empty, notified() ).Times( 0 );
    EXPECT_FALSE( queue.pop( value ) );
    ::testing::Mock::VerifyAndClearExpectations( &empty );

    EXPECT_CALL( empty, notified() ).Times( 1 );
    queue.push( 2 );
    queue.push( 3 );
    Buffer<int, 4> out;
    EXPECT_EQ( queue.pop( out ), 2u );
    ::testing::Mock::VerifyAndClearExpectations( &empty );

    EXPECT_CALL( empty, notified() ).Times( 0 );
    EXPECT_EQ( queue.pop( out ), 0u );
}

namespace
{
    struct Profile_item
    {
        static Queue_SPSC<Profile_item, 2>* queue;
        static bool remove_during_copy;
        int value = 0;

        Profile_item& operator=( const Profile_item& other )
        {
            value = other.value;
            if( remove_during_copy )
            {
                remove_during_copy = false;
                Profile_item removed;
                queue->pop( removed );
            }
            return *this;
        }
    };
    Queue_SPSC<Profile_item, 2>* Profile_item::queue = nullptr;
    bool Profile_item::remove_during_copy = false;
}

TEST( queue_spsc, profile_samples_occupancy_after_publication )
{
    Queue_SPSC<Profile_item, 2> queue { "profile_spsc" };
    Profile_item::queue = &queue;
    Profile_item item;
    ASSERT_TRUE( queue.push( item ) );
    EXPECT_EQ( queue.profile().peak_cnt(), 1u );

    // Simulate a consumer removing the previous item during the producer's copy.
    Profile_item::remove_during_copy = true;
    ASSERT_TRUE( queue.push( item ) );
    EXPECT_EQ( queue.size(), 1u );
    EXPECT_EQ( queue.profile().peak_cnt(), 1u );

    auto space = queue.get_space();
    ASSERT_TRUE( space.insert( item ) );
    queue.place( 1u );
    EXPECT_EQ( queue.profile().peak_cnt(), 2u );
    EXPECT_FALSE( queue.push( item ) );
    EXPECT_EQ( queue.profile().peak_cnt(), 2u );
    Profile_item::queue = nullptr;
}

TEST( queue_spsc, profile_can_be_read_while_producer_updates_peak )
{
    Queue_SPSC<int, 1024> queue { "concurrent_peak" };
    std::atomic<bool> ready { false };
    std::atomic<bool> done { false };
    bool monotonic = true;
    std::thread reader( [&]() {
        size_t previous = 0u;
        ready.store( true, std::memory_order_release );
        while( !done.load( std::memory_order_acquire ) )
        {
            const size_t peak = queue.profile().peak_cnt();
            monotonic = monotonic && ( peak >= previous );
            previous = peak;
        }
    } );
    while( !ready.load( std::memory_order_acquire ) )
    {
        std::this_thread::yield();
    }
    bool all_pushed = true;
    for( int i = 0; i < 1024; ++i )
    {
        all_pushed = queue.push( i ) && all_pushed;
    }
    done.store( true, std::memory_order_release );
    reader.join();
    EXPECT_TRUE( all_pushed );
    EXPECT_TRUE( monotonic );
    EXPECT_EQ( queue.profile().peak_cnt(), 1024u );
}
