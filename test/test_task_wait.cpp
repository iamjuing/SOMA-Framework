// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "test_common.h"

#include "soma/runtime/binary_semaphore.h"
#include "soma/runtime/task.h"
#include "soma/runtime/task_memory.h"
#include "soma/time.h"

namespace
{
    class Periodic_wait_task: public Task
    {
    public:
        explicit Periodic_wait_task( B_task_memory& memory )
            : Task( "periodic_wait", Priority_e::high, memory )
        {
        }

        Binary_semaphore m_completed { Binary_semaphore::Initial_state_e::busy };

    private:
        void loop( void ) override
        {
            constexpr uint32_t period_ms = 250u;

            sleep_period( period_ms );
            const uint64_t first_wakeup_ms = Time::uptime_ms();

            sleep( 65u );
            sleep_period( period_ms );
            const uint64_t elapsed_ms = Time::uptime_ms() - first_wakeup_ms;

            EXPECT_NEAR( elapsed_ms, period_ms, 20u );
            m_completed.give();
            wait_task_notification();
        }
    };

    class Semaphore_release_task: public Task
    {
    public:
        Semaphore_release_task( B_task_memory& memory,
                                Binary_semaphore& semaphore )
            : Task( "semaphore_release", Priority_e::high, memory ),
              m_semaphore( semaphore )
        {
        }

    private:
        void loop( void ) override
        {
            sleep( 30u );
            m_semaphore.give();
            wait_task_notification();
        }

        Binary_semaphore& m_semaphore;
    };
}

TEST( task_wait, periodic_sleep_preserves_the_scheduled_period )
{
    Task_memory<1000> task_storage;
    Periodic_wait_task task( task_storage );

    task.start();

    ASSERT_TRUE( task.m_completed.take( 5000u ) );
    task.stop();
}

TEST( task_wait, long_waits_honor_the_requested_duration )
{
    constexpr uint32_t wait_ms = 250u;

    uint64_t start_ms = Time::uptime_ms();
    Task::sleep( wait_ms );
    EXPECT_GE( Time::uptime_ms() - start_ms, wait_ms );

    start_ms = Time::uptime_ms();
    EXPECT_TRUE( Task::wait_task_notification( wait_ms ) );
    EXPECT_GE( Time::uptime_ms() - start_ms, wait_ms );
}

TEST( task_wait, long_semaphore_timeout_can_outlast_the_native_tick_range )
{
    Binary_semaphore semaphore { Binary_semaphore::Initial_state_e::busy };
    Task_memory<1000> task_storage;
    Semaphore_release_task task( task_storage, semaphore );

    task.start();

    // On a 16-bit, 1 kHz port, truncating this value gives a one-tick timeout.
    EXPECT_TRUE( semaphore.take( 65'537u ) );
    task.stop();
}
