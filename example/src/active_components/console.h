// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef EXAMPLE_CONSOLE_H_
#define EXAMPLE_CONSOLE_H_

#include <cstdint>

#include "soma.h"
#include "soma/containers/queue_endless.h"
#include "soma/io/blocking_output_stream.h"
#include "soma/observer_handler.h"
#include "soma/runtime/task_event.h"
#include "soma/runtime/task_startup_event.h"

using Console_task_profiler = SOMA::Task_profiler<16u, 5000u, 3u, 6u>;

class Console final: public SOMA::I_output_stream
{
public:
    Console( SOMA::Event_task& task,
             SOMA::I_input_stream& input_stream,
             SOMA::I_output_stream& output_stream,
             Console_task_profiler& task_profiler,
             SOMA::Memory_profiler& memory_profiler );
    ~Console() override;

    Result_e write( SOMA::Buffer_view<uint8_t> data ) override;

private:
    enum class Event_e: uint8_t
    {
        startup,
        input_ready,
        output_ready,
        write_request,
        write_finished
    };

    struct Event_t
    {
        Event_e type;
        SOMA::Buffer_view<uint8_t> data;
    };

    enum class State_e
    {
        idle,
        writing,
        writing_with_input,
        caller_notification_pending
    };

    SOMA::I_input_stream& m_input_stream;
    SOMA::I_output_stream& m_output_stream;
    Console_task_profiler& m_task_profiler;
    SOMA::Memory_profiler& m_memory_profiler;

    State_e m_state = State_e::idle;
    SOMA::Queue_endless<Event_t> m_events { "console" };
    SOMA::Buffer<uint8_t, 64u> m_input_buffer;

    SOMA::Observer_handler<Console> m_input_observer;
    SOMA::Observer_handler<Console> m_output_observer;
    SOMA::Task_startup_event<Console> m_startup_event;
    SOMA::Task_event<Console> m_queue_event;

    void post( Event_e event,
               SOMA::Buffer_view<uint8_t> data = {} );
    void pump();
    void FSM( const Event_t& event );
    void read_input();
    void process_keypress( uint8_t key );

    void on_startup();
    void on_queue_ready();
    void async_on_input_ready();
    void async_on_output_ready();
};

#endif // EXAMPLE_CONSOLE_H_
