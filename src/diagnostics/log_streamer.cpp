// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "soma/diagnostics/log_streamer.h"

#include "soma/runtime/event_task.h"

namespace SOMA
{
    namespace
    {
        constexpr size_t c_max_lines_per_write = 50u;
    }

    Log_streamer::Log_streamer( Event_task& task,
                                Log& log,
                                uint32_t truncation_pause_ms,
                                I_output_stream& output_stream,
                                uint32_t minimum_log_silence_ms )
        : mc_truncation_pause_ms( truncation_pause_ms ),
          mc_minimum_log_silence_ms( minimum_log_silence_ms ),
          m_log( log ),
          m_output_stream_consumer( task,
                                    m_log.consumer_queue(),
                                    output_stream,
                                    200u,
                                    c_max_lines_per_write * Log::line_buffer_size() ),
          m_event_log_full( task, m_log.log_paused_signal(), *this, &Log_streamer::on_log_full ),
          m_timer_pause( task, *this, &Log_streamer::on_pause_timeout ),
          m_timer_heartbeat( task, *this, &Log_streamer::on_heartbeat_timeout ),
          m_observer_log_drained( *this, &Log_streamer::on_log_drained ),
          m_event_startup( task, *this, &Log_streamer::on_startup )
    {
        ASSERT( mc_minimum_log_silence_ms <= m_timer_heartbeat.max_time_ms() );

        if( mc_minimum_log_silence_ms != 0u )
        {
            m_log.consumer_queue().queue_empty_signal().subscribe( m_observer_log_drained );
        }
    }

    Log_streamer::~Log_streamer()
    {
        if( mc_minimum_log_silence_ms != 0u )
        {
            m_log.consumer_queue().queue_empty_signal().unsubscribe( m_observer_log_drained );
        }
    }

    void Log_streamer::on_startup( void )
    {
        if( m_log.is_paused() )
        {
            on_log_full();
        }

        if( mc_minimum_log_silence_ms != 0u )
        {
            m_timer_heartbeat.start( mc_minimum_log_silence_ms );
        }
    }

    void Log_streamer::on_log_full( void )
    {
        // start polling for free space (flushing is managed by the output stream consumer in the background)
        m_timer_pause.start( mc_truncation_pause_ms );
    }

    void Log_streamer::on_pause_timeout( void )
    {
        // continue polling for free space
        if( m_log.try_resume() == false )
        {
            m_timer_pause.start( mc_truncation_pause_ms );
        }
    }

    void Log_streamer::on_log_drained( void )
    {
        // Queue removal and this synchronous callback run in the streamer's task.
        m_timer_heartbeat.start( mc_minimum_log_silence_ms );
    }

    void Log_streamer::on_heartbeat_timeout( void )
    {
        constexpr String_view c_heartbeat { "[SOMA]: log heartbeat" };
        constexpr size_t c_heartbeat_size = Log::mc_uptime_digits + Log::mc_uptime_separator.length() +
                                            c_heartbeat.length() + EOL.length();
        const auto& queue = m_log.consumer_queue();

        if( queue.is_empty() &&
            ( m_log.is_paused() == false ) &&
            ( queue.space() >= c_heartbeat_size ) )
        {
            Array<char, Log::line_buffer_size()> line_buffer;

            Log::Text_log_output( m_log, Log::Log_severity_e::info, nullptr, 0, line_buffer ) << c_heartbeat;

            m_output_stream_consumer.resume(); // bypass log batching (flush) so it does not extend the next silence interval
        }

        m_timer_heartbeat.start( mc_minimum_log_silence_ms );
    }
} // namespace SOMA
