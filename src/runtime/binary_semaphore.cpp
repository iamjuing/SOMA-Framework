// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "FreeRTOS/include/FreeRTOS.h"
#include "FreeRTOS/include/semphr.h"

#include "soma/assert.h"
#include "../internal.h"
#include "soma/runtime/binary_semaphore.h"
#include "soma/runtime/task.h"

namespace SOMA
{
    Binary_semaphore::Binary_semaphore( Initial_state_e initial_state )
    {
        m_handle = xSemaphoreCreateBinaryStatic( &m_buffer );

        if( initial_state == Initial_state_e::free )
        {
            ASSERT( xSemaphoreGive( m_handle ) == pdPASS );
        }
    }

    bool Binary_semaphore::try_take( void ) const
    {
        bool rv_taken = false;

        if( Task::in_ISR() )
        {
            auto yield = pdFALSE;

            if( xSemaphoreTakeFromISR( m_handle, &yield ) == pdPASS )
            {
                rv_taken = true;
                portYIELD_FROM_ISR( yield );
            }
        }
        else if( xSemaphoreTake( m_handle, 0 ) == pdPASS )
        {
            rv_taken = true;
        }

        return rv_taken;
    }

    void Binary_semaphore::take( void ) const
    {
        ASSERT( Task::in_ISR() == false );
        while( xSemaphoreTake( m_handle, Internal::c_indefinite_wait_ticks ) == pdFAIL )
        {
            // intentionally empty
        }
    }

    bool Binary_semaphore::take( uint32_t time_ms ) const
    {
        ASSERT( Task::in_ISR() == false );

        return ( time_ms > 0u ) &&
               Internal::wait_with_timeout_ms( time_ms, xQueueSemaphoreTake, m_handle );
    }

    void Binary_semaphore::give( void ) const
    {
        if( Task::in_ISR() )
        {
            auto yield = pdFALSE;

            // Giving an already-given semaphore is intentionally harmless.
            xSemaphoreGiveFromISR( m_handle, &yield );
            portYIELD_FROM_ISR( yield );
        }
        else
        {
            xSemaphoreGive( m_handle );
        }
    }
} // namespace SOMA
