// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "platform/windows/console_input_stream.h"

#include <algorithm>

#include "FreeRTOS/include/FreeRTOS.h"
#include "soma/runtime/critical_section.h"

Console_input_stream* Console_input_stream::mp_instance = nullptr;

Console_input_stream::Console_input_stream()
    : SOMA::I_input_stream( "console" ), m_input( GetStdHandle( STD_INPUT_HANDLE ) )
{
    ASSERT( mp_instance == nullptr );
    mp_instance = this;
    vPortSetInterruptHandler( mc_interrupt, &Console_input_stream::interrupt_handler );
    m_thread = CreateThread( nullptr, 0u, &Console_input_stream::thread_entry, this, 0u, nullptr );
    ASSERT( m_thread != nullptr );
}

Console_input_stream::~Console_input_stream()
{
    request_read_cancellation();
    m_stopping.store( true );
    CancelSynchronousIo( m_thread );
    WaitForSingleObject( m_thread, INFINITE );
    vPortSetInterruptHandler( mc_interrupt, nullptr );
    mp_instance = nullptr;
    CloseHandle( m_thread );
}

SOMA::I_input_stream::Result_e Console_input_stream::read( SOMA::Buffer<uint8_t>& out_buffer )
{
    ASSERT( out_buffer.space() > 0u );
    Result_e result = Result_e::ready;
    SOMA::Critical_section_guard guard;
    ASSERT( mp_pending_buffer == nullptr );
    if( m_data.remove( out_buffer ) == 0u )
    {
        mp_pending_buffer = &out_buffer;
        result = Result_e::wait;
    }
    return result;
}

void Console_input_stream::request_read_cancellation()
{
    SOMA::Critical_section_guard guard;
    const bool cancelled = mp_pending_buffer != nullptr;
    mp_pending_buffer = nullptr;
    guard.release();
    if( cancelled )
    {
        notify();
    }
}

DWORD WINAPI Console_input_stream::thread_entry( void* context )
{
    static_cast<Console_input_stream*>( context )->run();
    return 0u;
}

uint32_t Console_input_stream::interrupt_handler()
{
    if( mp_instance != nullptr )
    {
        mp_instance->on_interrupt();
    }
    // SOMA observers may have unblocked a higher-priority task.
    return pdTRUE;
}

void Console_input_stream::run()
{
    constexpr DWORD c_poll_ms = 10u;
    constexpr size_t c_chunk_size = 256u;
    while( !m_stopping.load() )
    {
        SOMA::Buffer<uint8_t> buffer = m_data.get_space();
        if( buffer.space() == 0u || m_input == nullptr || m_input == INVALID_HANDLE_VALUE )
        {
            Sleep( c_poll_ms );
        }
        else
        {
            DWORD received = 0u;
            const DWORD capacity = static_cast<DWORD>( std::min( buffer.space(), c_chunk_size ) );
            if( ReadFile( m_input, buffer.get_space().storage(), capacity, &received, nullptr ) != FALSE && received > 0u )
            {
                m_data.place( received );
                vPortGenerateSimulatedInterrupt( mc_interrupt );
            }
            else if( !m_stopping.load() )
            {
                Sleep( c_poll_ms );
            }
        }
    }
}

void Console_input_stream::on_interrupt()
{
    SOMA::Critical_section_guard guard;
    bool complete = false;
    if( mp_pending_buffer != nullptr && m_data.remove( *mp_pending_buffer ) > 0u )
    {
        mp_pending_buffer = nullptr;
        complete = true;
    }
    guard.release();
    if( complete )
    {
        notify();
    }
}
