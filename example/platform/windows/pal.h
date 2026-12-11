// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef WINDOWS_PLATFORM_PAL_H_
#define WINDOWS_PLATFORM_PAL_H_

#include <cstddef>
#include <cstdint>

#include "hardware_interface/i_led.h"
#include "platform/windows/console_input_stream.h"
#include "platform/windows/console_output_stream.h"
#include "soma/array.h"
#include "soma/diagnostics/log.h"
#include "soma/runtime/task_memory.h"

class Virtual_LED final: public I_LED
{
public:
    void set( bool is_on ) override
    {
        if( is_on )
        {
            ILOG << SOMA::Color::green << "LED ON" << SOMA::Color::standard;
        }
        else
        {
            ILOG << SOMA::Color::standard << "LED OFF";
        }
    }
};

class PAL
{
public:
    static constexpr size_t mc_log_capacity_B = 4096u;
    static constexpr size_t mc_startup_task_memory_size_B = 2048u;
    static constexpr size_t mc_heap_size_B = 20u * 1024u;
    static constexpr size_t mc_ring_heap_size_B = 10u * 1024u;

    // Available before the PAL instance is constructed.
    static SOMA::B_task_memory& startup_task_memory()
    {
        static SOMA::Task_memory<mc_startup_task_memory_size_B> memory;
        return memory;
    }

    static const SOMA::Array<SOMA::Array<uint8_t>, 1u>& heap_regions()
    {
        alignas( std::max_align_t ) static uint8_t storage[mc_heap_size_B];
        static const SOMA::Array<SOMA::Array<uint8_t>, 1u> regions { SOMA::Array<uint8_t> { storage } };
        return regions;
    }

    static const SOMA::Array<SOMA::Array<uint8_t>, 1u>& ring_heap_regions()
    {
        alignas( std::max_align_t ) static uint8_t storage[mc_ring_heap_size_B];
        static const SOMA::Array<SOMA::Array<uint8_t>, 1u> regions { SOMA::Array<uint8_t> { storage } };
        return regions;
    }

    static SOMA::Array<char>& log_storage()
    {
        static SOMA::Array<char, mc_log_capacity_B> storage;
        return storage;
    }

    Console_output_stream m_console_output;
    Console_input_stream m_console_input;
    Virtual_LED m_LED;
};

#endif // WINDOWS_PLATFORM_PAL_H_
