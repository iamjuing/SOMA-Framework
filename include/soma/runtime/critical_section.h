// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef SOMA_CRITICAL_SECTION_H_
#define SOMA_CRITICAL_SECTION_H_

#include <cstdint>

#include "FreeRTOS/include/FreeRTOS.h"
#include "FreeRTOS/include/task.h"

#include "soma/runtime/task.h"

namespace SOMA
{

    // Enters a critical section in the current task or interrupt context and
    // restores that context when the guard leaves scope.
    class Critical_section_guard
    {
    public:
        Critical_section_guard();
        ~Critical_section_guard();

        Critical_section_guard( const Critical_section_guard& ) = delete;
        Critical_section_guard& operator=( const Critical_section_guard& ) = delete;
        Critical_section_guard( Critical_section_guard&& ) = delete;
        Critical_section_guard& operator=( Critical_section_guard&& ) = delete;

        // Leaves the critical section early. Safe to call more than once.
        void release();

    private:
        void leave();

        bool m_from_isr;
        bool m_active = true;
        std::uintptr_t m_previous_state;
    };

    inline Critical_section_guard::Critical_section_guard()
        : m_from_isr( Task::in_ISR() ),
          m_previous_state( 0u )
    {
        if( m_from_isr )
        {
            m_previous_state = static_cast<std::uintptr_t>( taskENTER_CRITICAL_FROM_ISR() );
        }
        else
        {
            taskENTER_CRITICAL();
        }
    }

    inline Critical_section_guard::~Critical_section_guard()
    {
        if( m_active )
        {
            leave();
        }
    }

    inline void Critical_section_guard::leave()
    {
        if( m_from_isr )
        {
            taskEXIT_CRITICAL_FROM_ISR( static_cast<UBaseType_t>( m_previous_state ) );
        }
        else
        {
            taskEXIT_CRITICAL();
        }
    }
}

#endif // SOMA_CRITICAL_SECTION_H_
