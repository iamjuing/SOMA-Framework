// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "platform/windows/console_output_stream.h"

#include <algorithm>
#include <cstdlib>
#include <limits>

#include "FreeRTOS/include/FreeRTOS.h"
#include "platform/windows/windows_host.h"

Console_output_stream* Console_output_stream::mp_instance = nullptr;

Console_output_stream::Console_output_stream()
    : SOMA::I_output_stream( "console" ), m_output( GetStdHandle( STD_OUTPUT_HANDLE ) )
{
    ASSERT( mp_instance == nullptr );
    ASSERT( m_output != nullptr && m_output != INVALID_HANDLE_VALUE );
    m_work_event = CreateEvent( nullptr, FALSE, FALSE, nullptr );
    ASSERT( m_work_event != nullptr );
    mp_instance = this;
    vPortSetInterruptHandler( mc_interrupt, &Console_output_stream::interrupt_handler );
    m_thread = CreateThread( nullptr, 0u, &Console_output_stream::thread_entry, this, 0u, nullptr );
    ASSERT( m_thread != nullptr );
}

Console_output_stream::~Console_output_stream()
{
    ASSERT( m_state.load() == State::idle );
    m_stopping.store( true );
    SetEvent( m_work_event );
    CancelSynchronousIo( m_thread );
    WaitForSingleObject( m_thread, INFINITE );
    vPortSetInterruptHandler( mc_interrupt, nullptr );
    mp_instance = nullptr;
    CloseHandle( m_thread );
    CloseHandle( m_work_event );
}

SOMA::I_output_stream::Result_e Console_output_stream::write( SOMA::Buffer_view<uint8_t> data )
{
    Result_e result = Result_e::ready;
    if( m_state.load() != State::idle )
    {
        result = Result_e::unavailable;
    }
    else if( data.size() > 0u )
    {
        m_pending = data;
        m_state.store( State::writing );
        SetEvent( m_work_event );
        result = Result_e::wait;
    }
    return result;
}

DWORD WINAPI Console_output_stream::thread_entry( void* context )
{
    static_cast<Console_output_stream*>( context )->run();
    return 0u;
}

uint32_t Console_output_stream::interrupt_handler()
{
    if( mp_instance != nullptr )
    {
        mp_instance->on_interrupt();
    }
    return pdTRUE;
}

void Console_output_stream::run()
{
    while( !m_stopping.load() )
    {
        WaitForSingleObject( m_work_event, INFINITE );
        if( !m_stopping.load() )
        {
            const SOMA::Buffer_view<uint8_t> data = m_pending;
            size_t offset = 0u;
            bool succeeded = true;
            while( succeeded && offset < data.size() && !m_stopping.load() )
            {
                const size_t remaining = data.size() - offset;
                const DWORD count = static_cast<DWORD>( std::min( remaining, static_cast<size_t>( std::numeric_limits<DWORD>::max() ) ) );
                DWORD written = 0u;
                succeeded = ( WriteFile( m_output, data.array().storage() + offset, count, &written, nullptr ) != FALSE ) &&
                            ( written > 0u );
                offset += written;
            }
            if( !succeeded && !m_stopping.load() )
            {
                restore_windows_console_input();
                ExitProcess( EXIT_FAILURE );
            }
            if( !m_stopping.load() )
            {
                m_state.store( State::completed );
                vPortGenerateSimulatedInterrupt( mc_interrupt );
            }
        }
    }
}

void Console_output_stream::on_interrupt()
{
    if( m_state.load() == State::completed )
    {
        m_pending = {};
        m_state.store( State::idle );
        notify();
    }
}
