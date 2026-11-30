// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "FreeRTOS/include/FreeRTOS.h"
#include "FreeRTOS/include/semphr.h"

#include "soma/assert.h"
#include "../internal.h"
#include "soma/runtime/recursive_mutex.h"
#include "soma/runtime/task.h"

namespace SOMA
{
    Recursive_mutex::Recursive_mutex( void )
    {
        m_handle = xSemaphoreCreateRecursiveMutexStatic( &m_buffer );
    }

    bool Recursive_mutex::try_lock( void )
    {
        return lock( 0u );
    }

    void Recursive_mutex::lock( void )
    {
        ASSERT( Task::in_ISR() == false );
        while( xSemaphoreTakeRecursive( m_handle, Internal::c_indefinite_wait_ticks ) == pdFAIL )
        {
            // intentionally empty
        }
    }

    bool Recursive_mutex::lock( uint32_t time_ms )
    {
        ASSERT( Task::in_ISR() == false );

        return ( time_ms > 0u ) &&
               Internal::wait_with_timeout_ms( time_ms, xQueueTakeMutexRecursive, m_handle );
    }

    void Recursive_mutex::unlock( void )
    {
        ASSERT( Task::in_ISR() == false );
        ASSERT( xSemaphoreGiveRecursive( m_handle ) == pdPASS );
    }
} // namespace SOMA
