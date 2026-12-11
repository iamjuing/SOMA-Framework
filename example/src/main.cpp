// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "src/applications/application_blinky.h"
#include "src/main.h"

#include "soma.h"

namespace
{
    void startup_task( void* )
    {
        static SOMA::Application_factory<Application_blinky> application_factory;
        static SOMA::Ring_heap ring_heap { PAL::ring_heap_regions() };
        static SOMA::Log log { PAL::log_storage() };

        log.expose();

        ring_heap.expose();

        ILOG << "SOMA Framework Example";
        ILOG << SOMA::EOL;
        ILOG << "Press '?' for console usage.";
        ILOG << SOMA::EOL;

        auto& application = application_factory.create<Application_blinky>( log );

        application.launch();

        vTaskSuspend( nullptr );
    }
}

extern "C" [[noreturn]] void main_cpp( void )
{
    SOMA::run( startup_task, PAL::startup_task_memory(), PAL::heap_regions() );
}
