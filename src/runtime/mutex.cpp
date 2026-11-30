// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "FreeRTOS/include/FreeRTOS.h"
#include "FreeRTOS/include/semphr.h"

#include "soma/assert.h"
#include "../internal.h"
#include "soma/runtime/mutex.h"
#include "soma/runtime/task.h"

namespace SOMA
{
    Mutex::Mutex( void )
    {
        m_handle = xSemaphoreCreateMutexStatic( &m_buffer );
    }

    bool Mutex::is_locked( void ) const
    {
        return Task::in_ISR() ?
               ( uxSemaphoreGetCountFromISR( m_handle ) == 0u ) :
               ( uxSemaphoreGetCount( m_handle ) == 0u );
    }

    bool Mutex::try_lock( void ) const
    {
        // FreeRTOS mutexes support task context only and implement priority inheritance.
        ASSERT( Task::in_ISR() == false );

        return xSemaphoreTake( m_handle, 0 ) == pdPASS;
    }

    void Mutex::lock( void ) const
    {
        ASSERT( Task::in_ISR() == false );
        while( xSemaphoreTake( m_handle, Internal::c_indefinite_wait_ticks ) == pdFAIL )
        {
            // intentionally empty
        }
    }

    bool Mutex::lock( uint32_t time_ms ) const
    {
        ASSERT( Task::in_ISR() == false );

        return ( time_ms > 0u ) &&
               Internal::wait_with_timeout_ms( time_ms, xQueueSemaphoreTake, m_handle );
    }

    void Mutex::unlock( void ) const
    {
        ASSERT( Task::in_ISR() == false );
        ASSERT( xSemaphoreGive( m_handle ) == pdPASS );
    }
} // namespace SOMA
