// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "platform/windows/windows_host.h"

#include <windows.h>

#include "FreeRTOS/include/FreeRTOS.h"
#include "soma/text/string_view.h"

namespace
{
    DWORD g_scheduler_thread_id = 0u;
    HANDLE g_console_input_handle = INVALID_HANDLE_VALUE;
    DWORD g_original_input_mode = 0u;
    volatile LONG g_restore_input_mode = 0;

    BOOL WINAPI restore_console_on_exit( DWORD )
    {
        restore_windows_console_input();
        return FALSE;
    }

    void write_all( HANDLE handle, SOMA::Buffer_view<uint8_t> data )
    {
        size_t offset = 0u;
        bool succeeded = true;
        while( succeeded && offset < data.size() )
        {
            DWORD written = 0u;
            succeeded = ( WriteFile( handle, data.array().storage() + offset,
                                     static_cast<DWORD>( data.size() - offset ), &written, nullptr ) != FALSE ) &&
                        ( written > 0u );
            offset += written;
        }
    }
}

bool initialize_windows_host( void )
{
    bool initialized = true;
    g_scheduler_thread_id = GetCurrentThreadId();
    HANDLE output = GetStdHandle( STD_OUTPUT_HANDLE );
    if( output == nullptr || output == INVALID_HANDLE_VALUE )
    {
        initialized = false;
    }
    else
    {
        DWORD mode = 0u;
        if( GetConsoleMode( output, &mode ) != FALSE )
        {
            SetConsoleMode( output, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING );
        }
    }

    g_console_input_handle = GetStdHandle( STD_INPUT_HANDLE );
    if( initialized && g_console_input_handle != nullptr && g_console_input_handle != INVALID_HANDLE_VALUE )
    {
        DWORD mode = 0u;
        if( GetConsoleMode( g_console_input_handle, &mode ) != FALSE )
        {
            g_original_input_mode = mode;
            initialized = SetConsoleCtrlHandler( restore_console_on_exit, TRUE ) != FALSE;
            if( initialized )
            {
                initialized = SetConsoleMode( g_console_input_handle, mode & ~( ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT ) ) != FALSE;
                if( initialized )
                {
                    InterlockedExchange( &g_restore_input_mode, 1 );
                }
                else
                {
                    SetConsoleCtrlHandler( restore_console_on_exit, FALSE );
                }
            }
        }
    }
    if( !initialized )
    {
        restore_windows_console_input();
    }
    return initialized;
}

void restore_windows_console_input( void )
{
    if( InterlockedExchange( &g_restore_input_mode, 0 ) != 0 )
    {
        SetConsoleMode( g_console_input_handle, g_original_input_mode );
    }
}

// The Windows port exports its interrupt-state flag but not SOMA's query hook.
// Also check thread identity: native console work is never an interrupt context.
BaseType_t xPortIsInsideInterrupt( void )
{
    return ( ( GetCurrentThreadId() == g_scheduler_thread_id ) && ( xInsideInterrupt != pdFALSE ) ) ? pdTRUE : pdFALSE;
}

extern "C" void soma_firmware_idle_hook( void )
{
    // The Windows port runs its task threads at elevated host priority.
    Sleep( 1u );
}

[[noreturn]] void soma_firmware_panic( SOMA::String_view file_name,
                                       int line,
                                       SOMA::String_view message )
{
    restore_windows_console_input();
    // Emergency output bypasses logging, allocation, CRT locks, and the scheduler.
    const HANDLE error_handle = GetStdHandle( STD_ERROR_HANDLE );
    write_all( error_handle, SOMA::String_view( "SOMA firmware panic: " ) );
    write_all( error_handle, file_name );

    if( line > 0 )
    {
        constexpr size_t c_line_number_capacity = 10u;
        uint8_t digits[c_line_number_capacity] {};
        size_t start = c_line_number_capacity;
        unsigned int remaining = static_cast<unsigned int>( line );

        while( remaining > 0u )
        {
            --start;
            digits[start] = static_cast<uint8_t>( '0' + ( remaining % 10u ) );
            remaining /= 10u;
        }

        write_all( error_handle, SOMA::String_view( ":" ) );
        write_all( error_handle,
                   SOMA::Buffer_view<uint8_t>( SOMA::Array<const uint8_t>( digits + start,
                                                                           c_line_number_capacity - start ) ) );
    }

    write_all( error_handle, SOMA::String_view( ": " ) );
    write_all( error_handle, message );
    write_all( error_handle, SOMA::String_view( "\r\n" ) );

    if( IsDebuggerPresent() != FALSE )
    {
        DebugBreak();
    }

    ExitProcess( EXIT_FAILURE );
}
