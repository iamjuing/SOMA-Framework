// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "src/active_components/console.h"

#include "soma/io/i_input_stream.h"
#include "soma/text/text_output.h"

Console::Console( SOMA::Event_task& task,
                  SOMA::I_input_stream& input_stream,
                  SOMA::I_output_stream& output_stream,
                  Console_task_profiler& task_profiler,
                  SOMA::Memory_profiler& memory_profiler )
    : SOMA::I_output_stream( "console" ),
      m_input_stream( input_stream ),
      m_output_stream( output_stream ),
      m_task_profiler( task_profiler ),
      m_memory_profiler( memory_profiler ),
      m_input_observer( *this, &Console::async_on_input_ready ),
      m_output_observer( *this, &Console::async_on_output_ready ),
      m_startup_event( task, *this, &Console::on_startup ),
      m_queue_event( task, m_events.items_available_signal(), *this, &Console::on_queue_ready )
{
    m_input_stream.subscribe( m_input_observer );
    m_output_stream.subscribe( m_output_observer );
}

Console::~Console()
{
    // intentionally empty
}

Console::Result_e Console::write( SOMA::Buffer_view<uint8_t> data )
{
    post( Event_e::write_request, data );

    return Result_e::wait;
}

void Console::on_startup()
{
    post( Event_e::startup );
    // Requests can be queued before the event task starts.
    pump();
}

void Console::on_queue_ready()
{
    pump();
}

void Console::async_on_input_ready()
{
    post( Event_e::input_ready );
}

void Console::async_on_output_ready()
{
    post( Event_e::output_ready );
}

void Console::post( Event_e event,
                    SOMA::Buffer_view<uint8_t> data )
{
    m_events.push( { event, data } );
}

void Console::pump()
{
    Event_t event {};
    while( m_events.pop( event ) )
    {
        FSM( event );
    }
}

void Console::read_input()
{
    m_input_buffer.clear();

    const SOMA::I_input_stream::Result_e result = m_input_stream.read( m_input_buffer );

    if( result == SOMA::I_input_stream::Result_e::ready )
    {
        post( Event_e::input_ready );
    }
}

void Console::process_keypress( uint8_t key )
{
    SOMA::Blocking_output_stream blocking_output { m_output_stream };
    SOMA::Buffer<char, 124> line_buffer;
    SOMA::Text_output output { blocking_output, line_buffer };

    switch( key )
    {
        case '?':
            output << SOMA::EOL;
            output << "Console keyboard shortcuts:" << SOMA::EOL;
            output << "    ? = show console usage" << SOMA::EOL;
            output << "    t = task profiler" << SOMA::EOL;
            output << "    m = memory profiler" << SOMA::EOL;
            output << SOMA::EOL;
            break;

        case 't':
            output << SOMA::EOL;
            m_task_profiler.to_text( output );
            output << SOMA::EOL;
            break;

        case 'm':
            output << SOMA::EOL;
            m_memory_profiler.to_text( output );
            output << SOMA::EOL;
            break;

        default:
            // intentionally empty
            break;
    }

    output.flush();
}

void Console::FSM( const Event_t& event )
{
    const State_e state = m_state;

    if( event.type == Event_e::startup ||
        ( event.type == Event_e::input_ready && m_input_buffer.is_empty() ) )
    {
        read_input();
    }
    else
    {
        switch( state )
        {
            case State_e::idle:
            case State_e::caller_notification_pending:
                switch( event.type )
                {
                    case Event_e::input_ready:
                        m_input_stream.unsubscribe( m_input_observer );
                        m_output_stream.unsubscribe( m_output_observer );

                        for( const uint8_t key: m_input_buffer.view_items() )
                        {
                            process_keypress( key );
                        }

                        m_output_stream.subscribe( m_output_observer );
                        m_input_stream.subscribe( m_input_observer );

                        read_input();
                        break;

                    case Event_e::write_request:
                        ASSERT( state == State_e::idle );

                        if( m_output_stream.write( event.data ) == Result_e::wait )
                        {
                            m_state = State_e::writing;
                        }
                        else
                        {
                            m_state = State_e::caller_notification_pending;

                            post( Event_e::write_finished );
                        }
                        break;

                    case Event_e::write_finished:
                        ASSERT( state == State_e::caller_notification_pending );
                        m_state = State_e::idle;
                        notify();
                        break;

                    case Event_e::output_ready:
                        break;

                    default:
                        ASSERT( false );
                        break;
                }
                break;

            case State_e::writing:
            case State_e::writing_with_input:
                switch( event.type )
                {
                    case Event_e::input_ready:
                        ASSERT( state == State_e::writing );
                        m_state = State_e::writing_with_input;
                        break;

                    case Event_e::output_ready:
                        m_state = State_e::caller_notification_pending;

                        if( state == State_e::writing_with_input )
                        {
                            post( Event_e::input_ready );
                        }

                        post( Event_e::write_finished );
                        break;

                    default:
                        ASSERT( false );
                        break;
                }
                break;
        }
    }
}
