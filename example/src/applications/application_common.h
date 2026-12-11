// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef APPLICATION_COMMON_H_
#define APPLICATION_COMMON_H_

#include <cstdint>

#include "pal.h"
#include "src/active_components/console.h"

#include "soma/diagnostics/log_streamer.h"
#include "soma/runtime/b_application.h"
#include "soma/text/string_view.h"

class Application_common: public SOMA::B_application<PAL>
{
public:
    Application_common( SOMA::String_view name,
                        SOMA::Log& log )
        : SOMA::B_application<PAL>( name ),
          m_task_profiler( m_application_task ),
          m_console( m_application_task,
                     PAL::m_console_input,
                     PAL::m_console_output,
                     m_task_profiler,
                     m_memory_profiler ),
          m_log_streamer( m_application_task,
                          log,
                          mc_truncation_pause_ms,
                          m_console, 60 * 1000u )
    {
        // intentionally empty
    }

protected:
    SOMA::Task_memory<8192u> m_application_task_memory;
    SOMA::Event_task m_application_task { "application", SOMA::Task::Priority_e::normal, m_application_task_memory };

private:
    static constexpr uint32_t mc_truncation_pause_ms = 20u;

    Console_task_profiler m_task_profiler;
    SOMA::Memory_profiler m_memory_profiler;

    Console m_console;
    SOMA::Log_streamer m_log_streamer;
};

#endif // APPLICATION_COMMON_H_
