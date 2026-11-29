// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include <type_traits>

#include "test_common.h"
#include "soma/io/input_stream_selector.h"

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
                if( m_defer_notification ) { m_notification_due = true; }
                else { notify(); }
            }
        }
        void complete( uint8_t value )
        {
            prepare_completion( value );
            deliver_completion();
        }
        void prepare_completion( uint8_t value )
        {
            ASSERT_NE( nullptr, mp_buffer );
            EXPECT_TRUE( mp_buffer->insert( value ) );
            mp_buffer = nullptr;
            m_notification_due = true;
        }
        void deliver_completion( void )
        {
            ASSERT_TRUE( m_notification_due );
            m_notification_due = false;
            notify();
        }
        void spurious_notification( void ) { notify(); }
        Buffer<uint8_t>* mp_buffer = nullptr;
        bool m_ready = false;
        bool m_defer_notification = false;
        bool m_notification_due = false;
        uint8_t m_value = 0u;
        size_t m_reads = 0u;
        size_t m_cancellations = 0u;
    };

    struct Inputs
    {
        Input streams[3];
        Array<Input_stream_selector::Source, 3> sources { streams[0], streams[1], streams[2] };
        Input_stream_selector selector { "input_selector", sources };
        Notifications notifications { selector };
    };

}

TEST( input_stream_selector, selecting_after_an_unselected_read_wakes_the_reader )
{
    Inputs fixture;
    Buffer<uint8_t, 4> buffer;
    EXPECT_EQ( 3u, fixture.selector.size() );
    EXPECT_FALSE( fixture.selector.selected().has_value() );
    EXPECT_EQ( I_input_stream::Result_e::wait, fixture.selector.read( buffer ) );
    EXPECT_EQ( 0u, fixture.streams[0].m_reads );
    fixture.selector.select( 1u );
    EXPECT_EQ( 1u, fixture.notifications.m_count );
    EXPECT_EQ( 1u, fixture.selector.selected().value() );
    EXPECT_EQ( I_input_stream::Result_e::wait, fixture.selector.read( buffer ) );
    fixture.streams[1].complete( 7u );
    EXPECT_EQ( 2u, fixture.notifications.m_count );
    const Buffer_view<uint8_t> received = buffer;
    ASSERT_EQ( 1u, received.size() );
    EXPECT_EQ( 7u, *received.begin() );
}

TEST( input_stream_selector, reads_from_each_selected_index_without_fan_in )
{
    Inputs fixture;
    for( size_t index = 0u; index < 3u; ++index )
    {
        fixture.streams[index].m_ready = true;
        fixture.streams[index].m_value = static_cast<uint8_t>( index + 10u );
        fixture.selector.select( index );
        Buffer<uint8_t, 4> buffer;
        EXPECT_EQ( I_input_stream::Result_e::ready, fixture.selector.read( buffer ) );
        const Buffer_view<uint8_t> received = buffer;
        ASSERT_EQ( 1u, received.size() );
        EXPECT_EQ( index + 10u, *received.begin() );
    }
    EXPECT_EQ( 0u, fixture.notifications.m_count );
}

TEST( input_stream_selector, switching_cancels_the_old_read_and_ignores_old_notifications )
{
    Inputs fixture;
    Buffer<uint8_t, 4> buffer;
    fixture.selector.select( 0u );
    ASSERT_EQ( I_input_stream::Result_e::wait, fixture.selector.read( buffer ) );
    fixture.selector.select( 2u );
    EXPECT_EQ( nullptr, fixture.streams[0].mp_buffer );
    EXPECT_EQ( 1u, fixture.streams[0].m_cancellations );
    EXPECT_EQ( 1u, fixture.notifications.m_count );
    ASSERT_EQ( I_input_stream::Result_e::wait, fixture.selector.read( buffer ) );
    fixture.streams[0].spurious_notification();
    fixture.streams[1].spurious_notification();
    EXPECT_EQ( 1u, fixture.notifications.m_count );
    fixture.streams[2].complete( 8u );
    EXPECT_EQ( 2u, fixture.notifications.m_count );
    fixture.selector.select( 1u );
    EXPECT_EQ( 0u, fixture.streams[2].m_cancellations );
    EXPECT_EQ( 2u, fixture.notifications.m_count );
}

TEST( input_stream_selector, reselecting_the_current_stream_keeps_its_read )
{
    Inputs fixture;
    Buffer<uint8_t, 4> buffer;
    fixture.selector.select( 1u );
    ASSERT_EQ( I_input_stream::Result_e::wait, fixture.selector.read( buffer ) );
    fixture.selector.select( 1u );
    EXPECT_EQ( &buffer, fixture.streams[1].mp_buffer );
    EXPECT_EQ( 0u, fixture.streams[1].m_cancellations );
    EXPECT_EQ( 0u, fixture.notifications.m_count );
    fixture.streams[1].complete( 9u );
    EXPECT_EQ( 1u, fixture.notifications.m_count );
}

TEST( input_stream_selector, cancellation_and_deselection_each_complete_the_read )
{
    Inputs fixture;
    Buffer<uint8_t, 4> buffer;
    fixture.selector.select( 0u );
    ASSERT_EQ( I_input_stream::Result_e::wait, fixture.selector.read( buffer ) );
    fixture.selector.request_read_cancellation();
    EXPECT_EQ( 1u, fixture.notifications.m_count );
    EXPECT_EQ( nullptr, fixture.streams[0].mp_buffer );

    ASSERT_EQ( I_input_stream::Result_e::wait, fixture.selector.read( buffer ) );
    fixture.selector.deselect();
    EXPECT_FALSE( fixture.selector.selected().has_value() );
    EXPECT_EQ( 2u, fixture.notifications.m_count );
    fixture.streams[0].spurious_notification();
    EXPECT_EQ( 2u, fixture.notifications.m_count );
}

TEST( input_stream_selector, switching_waits_for_delayed_completion_before_notifying )
{
    Inputs fixture;
    Buffer<uint8_t, 4> buffer;
    fixture.selector.select( 0u );
    ASSERT_EQ( I_input_stream::Result_e::wait, fixture.selector.read( buffer ) );
    fixture.streams[0].prepare_completion( 42u );
    fixture.selector.select( 1u );
    fixture.selector.select( 0u );
    EXPECT_EQ( 0u, fixture.notifications.m_count );
    fixture.streams[0].deliver_completion();
    EXPECT_EQ( 1u, fixture.notifications.m_count );
    ASSERT_EQ( I_input_stream::Result_e::wait, fixture.selector.read( buffer ) );
    EXPECT_EQ( &buffer, fixture.streams[0].mp_buffer );
    fixture.streams[0].complete( 43u );
    EXPECT_EQ( 2u, fixture.notifications.m_count );
    EXPECT_BUFFER_EQ( buffer.view_items(), 42, 43 );
}

TEST( input_stream_selector, cancellation_can_complete_asynchronously )
{
    Inputs fixture;
    Buffer<uint8_t, 4> buffer;
    fixture.selector.select( 0u );
    fixture.streams[0].m_defer_notification = true;
    ASSERT_EQ( I_input_stream::Result_e::wait, fixture.selector.read( buffer ) );
    fixture.selector.request_read_cancellation();
    EXPECT_EQ( 0u, fixture.notifications.m_count );
    fixture.streams[0].deliver_completion();
    EXPECT_EQ( 1u, fixture.notifications.m_count );
    fixture.selector.request_read_cancellation();
    EXPECT_EQ( 1u, fixture.notifications.m_count );
}

TEST( input_stream_selector, cancellation_completes_an_unselected_read )
{
    Inputs fixture;
    Buffer<uint8_t, 4> buffer;
    ASSERT_EQ( I_input_stream::Result_e::wait, fixture.selector.read( buffer ) );
    fixture.selector.request_read_cancellation();
    EXPECT_EQ( 1u, fixture.notifications.m_count );
    fixture.selector.request_read_cancellation();
    EXPECT_EQ( 1u, fixture.notifications.m_count );
}

TEST( input_stream_selector, sources_remain_valid_after_selector_destruction )
{
    static_assert( !std::is_copy_constructible_v<Input_stream_selector> );
    static_assert( !std::is_move_constructible_v<Input_stream_selector> );
    static_assert( !std::is_copy_constructible_v<Input_stream_selector::Source> );
    static_assert( !std::is_move_constructible_v<Input_stream_selector::Source> );
    Input stream;
    Array<Input_stream_selector::Source, 1> sources { stream };
    Buffer<uint8_t, 4> buffer;
    {
        Input_stream_selector selector { "input", sources };
        Notifications notifications { selector };
        selector.select( 0u );
        ASSERT_EQ( I_input_stream::Result_e::wait, selector.read( buffer ) );
        stream.complete( 42u );
        EXPECT_EQ( 1u, notifications.m_count );
    }
    stream.spurious_notification();
    EXPECT_EQ( 1u, buffer.size() );
}

