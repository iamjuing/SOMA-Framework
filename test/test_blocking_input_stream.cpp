// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "test_common.h"

#include "soma/io/blocking_input_stream.h"
#include "soma/io/i_input_stream.h"
#include "soma/runtime/event_task.h"
#include "soma/runtime/signal.h"
#include "soma/runtime/task_event.h"
#include "soma/runtime/task_memory.h"

using namespace SOMA;

namespace
{
    class Mock_input_stream: public I_input_stream
    {
    public:
        Mock_input_stream()
            : I_input_stream( "mock" )
        {
            // intentionally empty
        }

        MOCK_METHOD( Result_e, read, ( Buffer<uint8_t>& out_buffer ), ( override ) );
        MOCK_METHOD( void, request_read_cancellation, (), ( override ) );

        void complete_read( void )
        {
            notify();
        }
    };

    class Async_cancel_input: public I_input_stream
    {
    public:
        Async_cancel_input(): I_input_stream( "async_cancel" ) {}
        Result_e read( Buffer<uint8_t>& buffer ) override
        {
            mp_buffer = &buffer;
            return Result_e::wait;
        }
        void request_read_cancellation() override { m_cancel_signal.emit(); }
        void finish_cancel()
        {
            EXPECT_TRUE( mp_buffer->insert( 0x42u ) );
            mp_buffer = nullptr;
            ++m_completions;
            notify();
        }
        Buffer<uint8_t>* mp_buffer = nullptr;
        unsigned m_completions = 0u;
        Signal m_cancel_signal;
        Task_memory<1000> m_memory;
        Event_task m_task { "cancel_input", Task::Priority_e::normal, m_memory };
        Task_event<Async_cancel_input> m_event { m_task, m_cancel_signal, *this, &Async_cancel_input::finish_cancel };
    };
}

TEST( blocking_input_stream, request_read_cancellation_on_timeout )
{
    Mock_input_stream input_stream;
    Blocking_input_stream blocking_input_stream( input_stream );
    Buffer<uint8_t, 3> buffer { 0x11u };

    EXPECT_CALL( input_stream, read( _ ) )
        .WillOnce( []( Buffer<uint8_t>& out_buffer ) {
            out_buffer.insert( 0x42u );
            return I_input_stream::Result_e::wait;
        } );
    EXPECT_CALL( input_stream, request_read_cancellation() )
        .WillOnce( [&]() { input_stream.complete_read(); } );

    blocking_input_stream.read( buffer, 1u );

    EXPECT_BUFFER_EQ( buffer.view_items(), 0x11, 0x42 );
}

TEST( blocking_input_stream, does_not_request_read_cancellationy_read )
{
    Mock_input_stream input_stream;
    Blocking_input_stream blocking_input_stream( input_stream );
    Buffer<uint8_t, 1> buffer;

    EXPECT_CALL( input_stream, read( _ ) )
        .WillOnce( []( Buffer<uint8_t>& out_buffer ) {
                       out_buffer.insert( 0x42u );

                       return I_input_stream::Result_e::ready;
                   } );
    EXPECT_CALL( input_stream, request_read_cancellation() )
        .Times( 0 );

    blocking_input_stream.read( buffer, 1u );

    EXPECT_BUFFER_EQ( buffer.view_items(), 0x42 );
}

TEST( blocking_input_stream, waits_for_asynchronous_cancellation_before_the_next_read )
{
    Async_cancel_input input_stream;
    Buffer<uint8_t, 3> buffer { 0x11u };

    {
        Blocking_input_stream blocking_input_stream( input_stream );
        input_stream.m_task.start();

        blocking_input_stream.read( buffer, 1u );
        EXPECT_EQ( 1u, input_stream.m_completions );
        EXPECT_BUFFER_EQ( buffer.view_items(), 0x11, 0x42 );
        blocking_input_stream.read( buffer, 1u );
        EXPECT_EQ( 2u, input_stream.m_completions );
        EXPECT_BUFFER_EQ( buffer.view_items(), 0x11, 0x42, 0x42 );
    }

    // Let the adapter detach before stopping the task that notifies it.
    input_stream.m_task.stop();
}
