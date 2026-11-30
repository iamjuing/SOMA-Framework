// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include <cstddef>
#include <cstdint>

#include "src/applications/application_blinky.h"
#include "src/main.h"

#include "soma.h"
#include "soma/runtime/ring_heap.h"

namespace
{
    constexpr size_t c_startup_memory_size_B = 2048u;
    SOMA::Task_memory<c_startup_memory_size_B> g_startup_memory;

    SOMA::Application_factory<Application_blinky> g_application_factory;

    void startup( void* )
    {
        alignas( std::max_align_t ) static uint8_t ring_heap_region[10u * 1024u];
        static SOMA::Array<uint8_t> ring_heap_regions[] { SOMA::Array<uint8_t>{ ring_heap_region } };
        static SOMA::Ring_heap ring_heap { SOMA::Array{ ring_heap_regions } };
        ring_heap.expose();

        auto& application = g_application_factory.create<Application_blinky>();

        ILOG << "SOMA Framework Example";
        ILOG << "Created application: " << application.name();

        application.launch();

        vTaskSuspend( nullptr );
    }
}

extern "C" [[noreturn]] void main_cpp( void )
{
    alignas( std::max_align_t ) static uint8_t heap_region[20u * 1024u];
    const SOMA::Array<uint8_t> heap_regions[] { SOMA::Array<uint8_t>{ heap_region } };

    SOMA::run( startup, g_startup_memory, heap_regions );
}
