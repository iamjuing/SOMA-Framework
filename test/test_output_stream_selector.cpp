// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include <functional>
#include <type_traits>
#include <vector>

#include "test_common.h"
#include "soma/io/input_stream_selector.h"
#include "soma/io/output_stream_selector.h"
#include "soma/runtime/task_memory.h"
#include "soma/runtime/task_startup_event.h"

namespace
{
    class Notifications: public Observer
    {
    public:
        explicit Notifications( const I_observable& source ): m_source( source ) { source.subscribe( *this ); }
        ~Notifications( void ) { m_source.unsubscribe( *this ); }
        size_t m_count = 0u;

    private:
        const I_observable& m_source;
        void notify_handler( void ) override { ++m_count; }
    };

    class Input: public I_input_stream
    {
    public:
        Input( void ): I_input_stream( "source" ) {}
        Result_e read( Buffer<uint8_t>& buffer ) override
        {
            EXPECT_EQ( nullptr, mp_buffer );
            ++m_reads;
            Result_e result = Result_e::wait;
            if( m_ready )
            {
                EXPECT_TRUE( buffer.insert( m_value ) );
                result = Result_e::ready;
            }
            else
            {
                mp_buffer = &buffer;
            }
            return result;
        }
        void request_read_cancellation( void ) override
        {
            ++m_cancellations;
            if( mp_buffer != nullptr )
            {
                mp_buffer = nullptr;
                notify();
            }
        }
        void complete( uint8_t value )
        {
            ASSERT_NE( nullptr, mp_buffer );
            EXPECT_TRUE( mp_buffer->insert( value ) );
            mp_buffer = nullptr;
            notify();
        }
        void spurious_notification( void ) { notify(); }
        Buffer<uint8_t>* mp_buffer = nullptr;
        bool m_ready = false;
        uint8_t m_value = 0u;
        size_t m_reads = 0u;
        size_t m_cancellations = 0u;
    };

    class Output: public I_output_stream
    {
    public:
        Output( void ): I_output_stream( "destination" ) {}
        Result_e write( Buffer_view<uint8_t> data ) override
        {
            ++m_writes;
            if( m_result == Result_e::wait ) { m_borrowed = data; }
            if( m_result == Result_e::ready ) { m_received.insert( m_received.end(), data.begin(), data.end() ); }
            if( m_on_write ) { m_on_write(); }
            if( m_complete_inline ) { complete(); }
            return m_result;
        }
        void complete( void )
        {
            m_borrowed = {};
            notify();
        }
        void spurious_notification( void ) { notify(); }
        Result_e m_result = Result_e::ready;
        size_t m_writes = 0u;
        bool m_complete_inline = false;
        Buffer_view<uint8_t> m_borrowed;
        std::function<void()> m_on_write;
        std::vector<uint8_t> m_received;
    };

    struct Inputs
    {
        Input streams[3];
        Array<Input_stream_selector::Source, 3> sources { streams[0], streams[1], streams[2] };
        Input_stream_selector selector { "input_selector", sources };
        Notifications notifications { selector };
    };

    struct Outputs
    {
        ~Outputs( void )
        {
            // Release borrowed storage even if an expectation above failed.
            for( Output& stream: streams )
            {
                stream.m_on_write = {};
                if( stream.m_borrowed.size() != 0u ) { stream.complete(); }
            }
        }
        Output streams[3];
        Array<Output_stream_selector::Source, 3> sources { streams[0], streams[1], streams[2] };
        Output_stream_selector selector { "output_selector", sources };
        Notifications notifications { selector };
    };
}

TEST( output_stream_selector, deselected_output_is_unavailable )
{
    Outputs fixture;
    const uint8_t data[] { 1u, 2u };
    EXPECT_EQ( 3u, fixture.selector.size() );
    EXPECT_FALSE( fixture.selector.selected().has_value() );
    EXPECT_EQ( I_output_stream::Result_e::unavailable, fixture.selector.write( Buffer_view<uint8_t>( Array( data ) ) ) );
    EXPECT_FALSE( fixture.selector.is_write_pending() );
    EXPECT_TRUE( fixture.selector.deselect() );
    for( const Output& stream: fixture.streams ) { EXPECT_EQ( 0u, stream.m_writes ); }
}

TEST( output_stream_selector, writes_only_to_the_selected_destination_and_propagates_unavailability )
{
    Outputs fixture;
    const uint8_t data[] { 3u, 4u };
    for( size_t index = 0u; index < 3u; ++index )
    {
        ASSERT_TRUE( fixture.selector.select( index ) );
        EXPECT_EQ( I_output_stream::Result_e::ready, fixture.selector.write( Buffer_view<uint8_t>( Array( data ) ) ) );
        EXPECT_EQ( ( std::vector<uint8_t> { 3u, 4u } ), fixture.streams[index].m_received );
        EXPECT_EQ( 1u, fixture.streams[index].m_writes );
    }
    fixture.streams[2].m_result = I_output_stream::Result_e::unavailable;
    EXPECT_EQ( I_output_stream::Result_e::unavailable, fixture.selector.write( Buffer_view<uint8_t>( Array( data ) ) ) );
    EXPECT_FALSE( fixture.selector.is_write_pending() );
    EXPECT_TRUE( fixture.selector.select( 0u ) );
}

TEST( output_stream_selector, a_borrowed_write_prevents_switching_until_completion )
{
    Outputs fixture;
    const uint8_t data[] { 5u, 6u };
    fixture.streams[0].m_result = I_output_stream::Result_e::wait;
    ASSERT_TRUE( fixture.selector.select( 0u ) );
    ASSERT_EQ( I_output_stream::Result_e::wait, fixture.selector.write( Buffer_view<uint8_t>( Array( data ) ) ) );
    EXPECT_TRUE( fixture.selector.is_write_pending() );
    EXPECT_FALSE( fixture.selector.select( 1u ) );
    EXPECT_FALSE( fixture.selector.deselect() );
    EXPECT_TRUE( fixture.selector.select( 0u ) );
    EXPECT_EQ( 0u, fixture.selector.selected().value() );
    EXPECT_EQ( data, fixture.streams[0].m_borrowed.begin() );
    fixture.streams[0].complete();
    EXPECT_EQ( 1u, fixture.notifications.m_count );
    EXPECT_FALSE( fixture.selector.is_write_pending() );
    EXPECT_TRUE( fixture.selector.select( 1u ) );
    EXPECT_TRUE( fixture.selector.deselect() );
}

TEST( output_stream_selector, another_stream_or_duplicate_notification_cannot_complete_a_write )
{
    Outputs fixture;
    const uint8_t data[] { 7u };
    fixture.streams[1].m_result = I_output_stream::Result_e::wait;
    ASSERT_TRUE( fixture.selector.select( 1u ) );
    ASSERT_EQ( I_output_stream::Result_e::wait, fixture.selector.write( Buffer_view<uint8_t>( Array( data ) ) ) );
    fixture.streams[0].spurious_notification();
    fixture.streams[2].spurious_notification();
    EXPECT_TRUE( fixture.selector.is_write_pending() );
    EXPECT_EQ( 0u, fixture.notifications.m_count );
    fixture.streams[1].complete();
    fixture.streams[1].spurious_notification();
    EXPECT_EQ( 1u, fixture.notifications.m_count );

    ASSERT_TRUE( fixture.selector.select( 2u ) );
    fixture.streams[2].m_result = I_output_stream::Result_e::wait;
    ASSERT_EQ( I_output_stream::Result_e::wait, fixture.selector.write( Buffer_view<uint8_t>( Array( data ) ) ) );
    fixture.streams[1].spurious_notification();
    EXPECT_TRUE( fixture.selector.is_write_pending() );
    fixture.streams[2].complete();
    EXPECT_EQ( 2u, fixture.notifications.m_count );
}

TEST( output_stream_selector, completion_inside_write_does_not_leave_a_pending_write )
{
    Outputs fixture;
    const uint8_t data[] { 8u };
    fixture.streams[0].m_result = I_output_stream::Result_e::wait;
    fixture.streams[0].m_complete_inline = true;
    ASSERT_TRUE( fixture.selector.select( 0u ) );
    EXPECT_EQ( I_output_stream::Result_e::wait, fixture.selector.write( Buffer_view<uint8_t>( Array( data ) ) ) );
    EXPECT_EQ( 1u, fixture.notifications.m_count );
    EXPECT_FALSE( fixture.selector.is_write_pending() );
    EXPECT_TRUE( fixture.selector.select( 2u ) );
}

TEST( output_stream_selector, changing_selection_from_inside_write_is_rejected )
{
    Outputs fixture;
    const uint8_t data[] { 9u };
    fixture.streams[0].m_result = I_output_stream::Result_e::unavailable;
    fixture.streams[0].m_on_write = [&]()
    {
        EXPECT_TRUE( fixture.selector.is_write_pending() );
        EXPECT_FALSE( fixture.selector.select( 1u ) );
        EXPECT_FALSE( fixture.selector.deselect() );
    };
    ASSERT_TRUE( fixture.selector.select( 0u ) );
    EXPECT_EQ( I_output_stream::Result_e::unavailable, fixture.selector.write( Buffer_view<uint8_t>( Array( data ) ) ) );
    EXPECT_TRUE( fixture.selector.select( 1u ) );
}

TEST( stream_selectors, input_and_output_can_select_different_indices_independently )
{
    Inputs input;
    Outputs output;
    input.selector.select( 0u );
    ASSERT_TRUE( output.selector.select( 2u ) );
    input.streams[0].m_ready = true;
    Buffer<uint8_t, 4> buffer;
    EXPECT_EQ( I_input_stream::Result_e::ready, input.selector.read( buffer ) );
    const uint8_t data[] { 10u };
    EXPECT_EQ( I_output_stream::Result_e::ready, output.selector.write( Buffer_view<uint8_t>( Array( data ) ) ) );
    EXPECT_EQ( 1u, input.streams[0].m_reads );
    EXPECT_EQ( 1u, output.streams[2].m_writes );
}

TEST( stream_selectors, empty_stream_tables_remain_unselected )
{
    Array<Input_stream_selector::Source, 0> inputs;
    Array<Output_stream_selector::Source, 0> outputs;
    Input_stream_selector input { "empty_input", inputs };
    Output_stream_selector output { "empty_output", outputs };
    Buffer<uint8_t, 4> buffer;
    EXPECT_EQ( I_input_stream::Result_e::wait, input.read( buffer ) );
    input.request_read_cancellation();
    input.deselect();
    EXPECT_EQ( I_output_stream::Result_e::unavailable, output.write( buffer ) );
    EXPECT_TRUE( output.deselect() );
    EXPECT_EQ( 0u, input.size() );
    EXPECT_EQ( 0u, output.size() );
}

TEST( stream_selectors, stream_completions_can_arrive_from_another_task )
{
    Inputs input;
    Outputs output;
    Buffer<uint8_t, 4> buffer;
    const uint8_t data[] { 11u };
    input.selector.select( 1u );
    ASSERT_TRUE( output.selector.select( 2u ) );
    output.streams[2].m_result = I_output_stream::Result_e::wait;
    ASSERT_EQ( I_input_stream::Result_e::wait, input.selector.read( buffer ) );
    ASSERT_EQ( I_output_stream::Result_e::wait,
               output.selector.write( Buffer_view<uint8_t>( Array( data ) ) ) );

    struct Producer
    {
        Producer( Input& input, Output& output ): m_input( input ), m_output( output ) {}
        void complete( void )
        {
            m_input.complete( 12u );
            m_output.complete();
            m_done = true;
        }
        Input& m_input;
        Output& m_output;
        Task_memory<1000> m_memory;
        Event_task m_task { "selector_producer", Task::Priority_e::normal, m_memory };
        Task_startup_event<Producer> m_startup { m_task, *this, &Producer::complete };
        std::atomic_bool m_done { false };
    } producer { input.streams[1], output.streams[2] };
    producer.m_task.start();
    const bool done = wait_until_true( 1000u, [&]() { return producer.m_done.load(); } );
    producer.m_task.stop();
    ASSERT_TRUE( done );
    EXPECT_EQ( 1u, input.notifications.m_count );
    EXPECT_EQ( 1u, output.notifications.m_count );
    EXPECT_FALSE( output.selector.is_write_pending() );
    EXPECT_TRUE( output.selector.select( 0u ) );
    const Buffer_view<uint8_t> received = buffer;
    ASSERT_EQ( 1u, received.size() );
    EXPECT_EQ( 12u, *received.begin() );
}

TEST( output_stream_selector, sources_remain_valid_after_selector_destruction )
{
    static_assert( !std::is_copy_constructible_v<Output_stream_selector> );
    static_assert( !std::is_move_constructible_v<Output_stream_selector> );
    static_assert( !std::is_copy_constructible_v<Output_stream_selector::Source> );
    static_assert( !std::is_move_constructible_v<Output_stream_selector::Source> );
    Output stream;
    Array<Output_stream_selector::Source, 1> sources { stream };
    const uint8_t data[] { 42u };
    stream.m_result = I_output_stream::Result_e::wait;
    {
        Output_stream_selector selector { "output", sources };
        Notifications notifications { selector };
        ASSERT_TRUE( selector.select( 0u ) );
        ASSERT_EQ( I_output_stream::Result_e::wait, selector.write( Buffer_view<uint8_t>( Array( data ) ) ) );
        stream.complete();
        EXPECT_EQ( 1u, notifications.m_count );
    }
    stream.spurious_notification();
    EXPECT_EQ( 1u, stream.m_writes );
}
