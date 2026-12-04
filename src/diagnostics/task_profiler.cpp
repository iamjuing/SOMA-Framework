// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include <algorithm>
#include <cstring>
#include <type_traits>

#include "soma/diagnostics/task_profiler.h"
#include "soma/runtime/scheduler_suspension_guard.h"

extern "C"
{
    UBaseType_t uxTaskGetActiveTaskCount( void );
    BaseType_t xTaskGetNextSystemState( TaskStatus_t* p_task_status,
                                        char* p_task_name,
                                        UBaseType_t* p_last_task_number,
                                        BaseType_t* p_has_last_task_number );
    SOMA::Internal::Task_runtime_counter_t ulTaskGetTotalRunTime( void );
}

static_assert( std::is_same_v<SOMA::Internal::Task_runtime_counter_t, decltype( TaskStatus_t::ulRunTimeCounter )>,
               "SOMA and FreeRTOS run-time counter types must match." );

namespace SOMA::Internal
{
    Task_runtime_counter_t task_profiler_total_runtime( void )
    {
        return ulTaskGetTotalRunTime();
    }

    size_t task_profiler_active_task_count( void )
    {
        return static_cast<size_t>( uxTaskGetActiveTaskCount() );
    }

    bool task_profiler_next_task( Task_profiler_cursor_t& cursor,
                                  char* task_name,
                                  size_t task_name_capacity,
                                  uint32_t& task_number,
                                  int& task_state,
                                  uint32_t& base_priority,
                                  Task_runtime_counter_t& runtime_counter )
    {
        configASSERT( task_name != nullptr );
        configASSERT( task_name_capacity >= configMAX_TASK_NAME_LEN );

        TaskStatus_t task_status {};
        char native_task_name[configMAX_TASK_NAME_LEN] {};
        UBaseType_t last_task_number = static_cast<UBaseType_t>( cursor.last_task_number );
        BaseType_t has_last_task_number = cursor.has_last_task_number ? pdTRUE : pdFALSE;
        BaseType_t task_found;

        {
            Scheduler_suspension_guard scheduler_suspension;

            task_found = xTaskGetNextSystemState( &task_status,
                                                  native_task_name,
                                                  &last_task_number,
                                                  &has_last_task_number );

            if( ( task_found == pdTRUE ) && ( task_status.eCurrentState == eSuspended ) )
            {
                task_status.eCurrentState = eTaskGetState( task_status.xHandle );
            }
        }

        const bool rv_task_found = task_found != pdFALSE;

        if( rv_task_found )
        {
            cursor.last_task_number = static_cast<uint32_t>( last_task_number );
            cursor.has_last_task_number = has_last_task_number != pdFALSE;
            task_number = static_cast<uint32_t>( task_status.xTaskNumber );
            task_state = static_cast<int>( task_status.eCurrentState );
            base_priority = static_cast<uint32_t>( task_status.uxBasePriority );
            runtime_counter = task_status.ulRunTimeCounter;
            std::memcpy( task_name, native_task_name, std::min( task_name_capacity, sizeof( native_task_name ) ) );
            task_name[task_name_capacity - 1u] = '\0';
        }

        return rv_task_found;
    }

    uint32_t task_profiler_percent_x100( Task_runtime_counter_t task_runtime_counter,
                                         Task_runtime_counter_t total_runtime_counter )
    {
        uint32_t rv_percent_x100;

        if( total_runtime_counter == 0u )
        {
            rv_percent_x100 = 0u;
        }
        else if( task_runtime_counter >= total_runtime_counter )
        {
            rv_percent_x100 = 10000u;
        }
        else if( task_runtime_counter <= ( UINT64_MAX / 10000u ) )
        {
            rv_percent_x100 = static_cast<uint32_t>( ( static_cast<uint64_t>( task_runtime_counter ) * 10000u ) /
                                                     total_runtime_counter );
        }
        else
        {
            // Compute four fractional decimal digits without overflowing a 64-bit
            // product. Each addition reduces modulo the total before it can overflow.
            rv_percent_x100 = 0u;

            Task_runtime_counter_t remainder = task_runtime_counter;

            for( unsigned digit_index = 0u; digit_index < 4u; ++digit_index )
            {
                Task_runtime_counter_t next_remainder = 0u;
                uint32_t digit = 0u;

                for( unsigned addition = 0u; addition < 10u; ++addition )
                {
                    if( next_remainder >= ( total_runtime_counter - remainder ) )
                    {
                        next_remainder -= total_runtime_counter - remainder;
                        ++digit;
                    }
                    else
                    {
                        next_remainder += remainder;
                    }
                }
                remainder = next_remainder;
                rv_percent_x100 = ( rv_percent_x100 * 10u ) + digit;
            }
        }

        return rv_percent_x100;
    }
}
