// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "test_common.h"
#include "soma/containers/queue_spsc.h"
#include "soma/io/input_stream_queue_producer.h"
#include "soma/runtime/task_memory.h"

namespace
{
    class Test_input_stream: public I_input_stream
    {
    public:
        Test_input_stream(): I_input_stream( "input" ) {}

        Result_e read( Buffer<uint8_t>& out_buffer ) override
        {
            if( m_first_read )
            {
                m_first_read = false;
                out_buffer.insert( 42u );
                return Result_e::ready;
            }
            return Result_e::wait;
        }

        void request_read_cancellation( void ) override {}

    private:
        bool m_first_read = true;
    };
}

TEST( input_stream_queue_producer, commits_ready_data_through_interface )
{
    Task_memory<1000> memory;
    Event_task task( "producer", Task::Priority_e::high, memory );
    Queue_SPSC<uint8_t, 1> queue( "queue" );
    I_bounded_queue<uint8_t>& bounded = queue;
    I_single_producer_queue<uint8_t>& writer = queue;
    Test_input_stream stream;
    Input_stream_queue_producer<uint8_t> producer( task, writer, stream );

    task.start();
    const bool received = wait_until_true( 1000u, [&]() { return queue.size() == 1u; } );
    task.stop();

    ASSERT_TRUE( received );
    uint8_t item = 0u;
    EXPECT_TRUE( queue.pop( item ) );
    EXPECT_EQ( item, 42u );
}
