// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef WINDOWS_CONSOLE_OUTPUT_STREAM_H_
#define WINDOWS_CONSOLE_OUTPUT_STREAM_H_

#include <windows.h>
#include <atomic>

#include "soma/io/i_output_stream.h"

class Console_output_stream final: public SOMA::I_output_stream
{
public:
    Console_output_stream();
    ~Console_output_stream() override;

    Result_e write( SOMA::Buffer_view<uint8_t> data ) override;

private:
    enum class State { idle, writing, completed };
    static constexpr uint32_t mc_interrupt = 4u;
    static Console_output_stream* mp_instance;

    HANDLE m_output;
    HANDLE m_work_event = nullptr;
    HANDLE m_thread = nullptr;
    std::atomic<bool> m_stopping { false };
    std::atomic<State> m_state { State::idle };
    SOMA::Buffer_view<uint8_t> m_pending;

    static DWORD WINAPI thread_entry( void* context );
    static uint32_t interrupt_handler();
    void run();
    void on_interrupt();
};

#endif // WINDOWS_CONSOLE_OUTPUT_STREAM_H_
