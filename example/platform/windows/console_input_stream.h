// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef WINDOWS_CONSOLE_INPUT_STREAM_H_
#define WINDOWS_CONSOLE_INPUT_STREAM_H_

#include <windows.h>
#include <atomic>

#include "soma/containers/ring_buffer.h"
#include "soma/io/i_input_stream.h"

class Console_input_stream final: public SOMA::I_input_stream
{
public:
    Console_input_stream();
    ~Console_input_stream() override;

    Result_e read( SOMA::Buffer<uint8_t>& out_buffer ) override;
    void request_read_cancellation() override;

private:
    static constexpr uint32_t mc_interrupt = 3u;
    static constexpr size_t mc_capacity = 8192u;
    static Console_input_stream* mp_instance;

    HANDLE m_input;
    HANDLE m_thread = nullptr;
    std::atomic<bool> m_stopping { false };
    SOMA::Ring_buffer<uint8_t, mc_capacity> m_data;
    SOMA::Buffer<uint8_t>* mp_pending_buffer = nullptr;

    static DWORD WINAPI thread_entry( void* context );
    static uint32_t interrupt_handler();
    void run();
    void on_interrupt();
};

#endif // WINDOWS_CONSOLE_INPUT_STREAM_H_
