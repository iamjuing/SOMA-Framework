// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "FreeRTOS/include/FreeRTOS.h"
#include "FreeRTOS/include/semphr.h"

#include "soma/assert.h"
#include "../internal.h"
#include "soma/runtime/semaphore.h"
#include "soma/runtime/task.h"

namespace SOMA
{
    Semaphore::Semaphore( uint32_t max_count,
                          uint32_t initial_count )
    {
        m_handle = xSemaphoreCreateCountingStatic( max_count, initial_count, &m_buffer );
    }

    bool Semaphore::try_take( void ) const
    {
        bool rv_taken;

        if( Task::in_ISR() )
        {
            auto yield = pdFALSE;

            rv_taken = xSemaphoreTakeFromISR( m_handle, &yield ) == pdPASS;

            if( rv_taken )
            {
                portYIELD_FROM_ISR( yield );
            }
        }
        else
        {
            rv_taken = xSemaphoreTake( m_handle, 0 ) == pdPASS;
        }

        return rv_taken;
    }

    void Semaphore::take( void ) const
    {
        ASSERT( Task::in_ISR() == false );
        while( xSemaphoreTake( m_handle, Internal::c_indefinite_wait_ticks ) == pdFAIL )
        {
            // intentionally empty
        }
    }

    bool Semaphore::take( uint32_t time_ms ) const
    {
        ASSERT( Task::in_ISR() == false );

        return ( time_ms > 0u ) &&
               Internal::wait_with_timeout_ms( time_ms, xQueueSemaphoreTake, m_handle );
    }

    void Semaphore::give( void ) const
    {
        if( Task::in_ISR() )
        {
            auto yield = pdFALSE;

            // Giving at the maximum count is intentionally harmless.
            xSemaphoreGiveFromISR( m_handle, &yield );
            portYIELD_FROM_ISR( yield );
        }
        else
        {
            xSemaphoreGive( m_handle );
        }
    }
} // namespace SOMA
