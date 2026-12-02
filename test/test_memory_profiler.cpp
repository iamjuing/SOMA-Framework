// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "gtest/gtest.h"

#include "FreeRTOS/include/FreeRTOS.h"
#include "FreeRTOS/include/task.h"
#include "FreeRTOS/include/queue.h"

#include "soma/text/string.h"
#include "soma/diagnostics/memory_profiler.h"
#include "soma/runtime/heap.h"
#include "soma/runtime/ring_heap.h"
#include "soma/containers/queue_mpsc.h"
#include "soma/containers/queue_endless.h"
#include <algorithm>
#include <string>
#include "soma/text/text_string_output.h"

using namespace SOMA;

namespace
{

bool contains( String_view text,
               String_view expected )
{
    size_t position = 0u;

    return text.find( expected, position );
}

void dormant_task( [[maybe_unused]] void* parameter )
{
    vTaskDelay( portMAX_DELAY );
}

} // namespace

TEST( memory_profiler, renders_active_task_stack_and_excludes_deleted_task )
{
    constexpr char c_task_name[] = "memory_task";
    TaskHandle_t task_handle = nullptr;
    Memory_profiler profiler;
    String::Length<4096u> output_text;
    Text_string_output output { output_text };

    ASSERT_EQ( xTaskCreate( dormant_task,
                            c_task_name,
                            configMINIMAL_STACK_SIZE,
                            nullptr,
                            1u,
                            &task_handle ),
               pdPASS );

    profiler.to_text( output );

    String::Length<32u> heap_capacity_text;
    Text_string_output heap_capacity_output { heap_capacity_text };
    heap_capacity_output << bytes( Heap::statistics().capacity_B, 1u );

    EXPECT_TRUE( contains( output_text, heap_capacity_text ) );
    EXPECT_TRUE( contains( output_text, c_task_name ) );

    vTaskDelete( task_handle );

    output_text.clear();
    profiler.to_text( output );

    EXPECT_FALSE( contains( output_text, c_task_name ) );
}

TEST( memory_profiler, reports_ring_heap_only_while_exposed )
{
    alignas( std::max_align_t ) uint8_t storage[512] {};
    Array<uint8_t> region[] { { Array<uint8_t>{ storage } } };
    Ring_heap heap { Array<const Array<uint8_t>>{ region } };
    Memory_profiler profiler;
    String::Length<4096u> output_text;
    Text_string_output output { output_text };

    void* p_block = heap.allocate( 17u );
    ASSERT_NE( p_block, nullptr );
    profiler.to_text( output );
    EXPECT_FALSE( contains( output_text, " ring " ) );

    heap.expose();
    EXPECT_EQ( heap.allocate( 0u ), nullptr );
    const auto stats = heap.statistics();
    output_text.clear();
    profiler.to_text( output );
    EXPECT_TRUE( contains( output_text, "Type" ) );
    EXPECT_TRUE( contains( output_text, "Capacity" ) );
    EXPECT_TRUE( contains( output_text, "Failures" ) );
    EXPECT_TRUE( contains( output_text, "Usage" ) );
    EXPECT_TRUE( contains( output_text, "Peak" ) );
    EXPECT_TRUE( contains( output_text, "Usage [%]" ) );
    EXPECT_TRUE( contains( output_text, " ring " ) );
    std::string rendered;
    for( char c: output_text.view() )
    {
        rendered += c;
    }
    const auto ring_pos = rendered.find( "ring " );
    ASSERT_NE( ring_pos, std::string::npos );
    const auto ring_line = rendered.substr( ring_pos, rendered.find( '\n', ring_pos ) - ring_pos );
    String::Length<20u> expected_capacity;
    Text_string_output capacity_output { expected_capacity };
    capacity_output << bytes( stats.capacity_B, 1u );
    String::Length<20u> expected_usage;
    Text_string_output usage_output { expected_usage };
    usage_output << bytes( stats.occupied_B, 1u );
    String::Length<20u> expected_peak;
    expected_peak.fraction( static_cast<uint32_t>( stats.peak_occupied_B ) * 100u,
                            static_cast<uint32_t>( stats.capacity_B ), "%u", 1u );
    const auto has_cell_value = []( const std::string& cell, String_view value )
    {
        return cell.find( std::string( value.begin(), value.end() ) ) != std::string::npos;
    };
    EXPECT_TRUE( has_cell_value( ring_line.substr( 11u, 10u ), expected_capacity.view() ) );
    EXPECT_EQ( ring_line.substr( 22u, 8u ), "       1" );
    EXPECT_TRUE( has_cell_value( ring_line.substr( 31u, 10u ), expected_usage.view() ) );
    EXPECT_TRUE( has_cell_value( ring_line.substr( 42u, 9u ), expected_peak.view() ) );
    heap.hide();
    output_text.clear();
    profiler.to_text( output );
    EXPECT_FALSE( contains( output_text, " ring " ) );
    heap.deallocate( p_block );
}

TEST( memory_profiler, reports_exposed_ring_heap_by_default )
{
    alignas( std::max_align_t ) uint8_t storage[512] {};
    Array<uint8_t> region[] { { Array<uint8_t>{ storage } } };
    Ring_heap heap { Array<const Array<uint8_t>>{ region } };
    heap.expose();
    Memory_profiler profiler;
    String::Length<4096u> output_text;
    Text_string_output output { output_text };
    profiler.to_text( output );
    EXPECT_TRUE( contains( output_text, " ring " ) );
    heap.hide();
}

TEST( memory_profiler, reports_bounded_and_endless_queue_profiles )
{
    alignas( std::max_align_t ) uint8_t storage[512] {};
    Array<uint8_t> regions[] { { Array<uint8_t>{ storage } } };
    Ring_heap heap { Array<const Array<uint8_t>>{ regions } };
    Queue_MPSC<int, 4> bounded { "bounded_profile" };
    Queue_SPSC<uint16_t, 3> single { "single_profile" };
    Queue_endless<int> endless { "endless_profile", heap };
#if SOMA_CONFIG_MAX_FREERTOS_QUEUE_COUNT > 0
    QueueHandle_t freertos_queue = xQueueCreate( 5u, sizeof( int ) );
    ASSERT_NE( freertos_queue, nullptr );
    vQueueAddToRegistry( freertos_queue, "freertos_profile" );
    const int item = 42;
    ASSERT_EQ( xQueueSend( freertos_queue, &item, 0u ), pdPASS );
#endif
    EXPECT_TRUE( bounded.push( 1 ) );
    EXPECT_TRUE( single.push( 7 ) );
    EXPECT_TRUE( bounded.push( 2 ) );
    EXPECT_TRUE( endless.push( 1 ) );
    EXPECT_TRUE( endless.push( 2 ) );
    EXPECT_TRUE( endless.push( 3 ) );

    const I_queue<int>& bounded_interface = bounded;
    const I_queue<uint16_t>& single_interface = single;
    const I_queue<int>& endless_interface = endless;
    EXPECT_EQ( bounded_interface.profile().name(), "bounded_profile" );
    EXPECT_EQ( bounded_interface.profile().peak_cnt(), 2u );
    EXPECT_EQ( bounded_interface.profile().capacity(), 4u );
    EXPECT_EQ( bounded_interface.profile().item_size_B(), sizeof( int ) );
    EXPECT_EQ( single_interface.profile().name(), "single_profile" );
    EXPECT_EQ( single_interface.profile().peak_cnt(), 1u );
    EXPECT_EQ( single_interface.profile().capacity(), 3u );
    EXPECT_EQ( single_interface.profile().item_size_B(), sizeof( uint16_t ) );
    EXPECT_EQ( endless_interface.profile().name(), "endless_profile" );
    EXPECT_EQ( endless_interface.profile().peak_cnt(), 3u );
    EXPECT_EQ( endless_interface.profile().capacity(), 0u );
    EXPECT_EQ( endless_interface.profile().item_size_B(), sizeof( int ) );

    const auto* bounded_record = Queue_profile_record::find_object( "bounded_profile" );
    ASSERT_NE( bounded_record, nullptr );
    EXPECT_EQ( bounded_record->peak_cnt(), bounded_interface.profile().peak_cnt() );
    EXPECT_EQ( bounded_record->capacity(), bounded_interface.profile().capacity() );
    EXPECT_EQ( bounded_record->item_size_B(), bounded_interface.profile().item_size_B() );

    Memory_profiler profiler;
    String::Length<4096u> output_text;
    Text_string_output output { output_text };
    profiler.to_text( output );
    const String_view view = output_text.view();
    std::string rendered;
    for( char c: view )
    {
        rendered += c;
    }
    const auto bounded_pos = rendered.find( "bounded_profile" );
    const auto single_pos = rendered.find( "single_profile" );
    const auto endless_pos = rendered.find( "endless_profile" );
    const auto task_header_pos = rendered.find( "Task Name" );
    const auto heap_header_pos = rendered.find( "Heap Type" );
    const auto queue_header_pos = rendered.find( "SOMA Queue Name" );
    const auto endless_header_pos = rendered.find( "SOMA Endless Queue Name" );
    ASSERT_NE( bounded_pos, std::string::npos );
    ASSERT_NE( single_pos, std::string::npos );
    ASSERT_NE( endless_pos, std::string::npos );
    ASSERT_NE( task_header_pos, std::string::npos );
    ASSERT_NE( heap_header_pos, std::string::npos );
    ASSERT_NE( queue_header_pos, std::string::npos );
    ASSERT_NE( endless_header_pos, std::string::npos );
    EXPECT_LT( task_header_pos, heap_header_pos );
    EXPECT_LT( heap_header_pos, queue_header_pos );
    EXPECT_LT( queue_header_pos, bounded_pos );
    EXPECT_LT( queue_header_pos, single_pos );
    EXPECT_LT( bounded_pos, endless_header_pos );
    EXPECT_LT( single_pos, endless_header_pos );
    EXPECT_LT( endless_header_pos, endless_pos );
    EXPECT_EQ( rendered.find( "bounded_profile", bounded_pos + 1u ), std::string::npos );
    EXPECT_EQ( rendered.find( "single_profile", single_pos + 1u ), std::string::npos );
    EXPECT_EQ( rendered.find( "endless_profile", endless_pos + 1u ), std::string::npos );
    const auto bounded_line = rendered.substr( bounded_pos, rendered.find( '\n', bounded_pos ) - bounded_pos );
    const auto endless_line = rendered.substr( endless_pos, rendered.find( '\n', endless_pos ) - endless_pos );
    EXPECT_NE( bounded_line.find( "50.0" ), std::string::npos );
    EXPECT_EQ( std::count( endless_line.begin(), endless_line.end(), '-' ), 0 );
    EXPECT_NE( endless_line.find( "3" ), std::string::npos );
#if SOMA_CONFIG_MAX_FREERTOS_QUEUE_COUNT > 0
    const auto freertos_header_pos = rendered.find( "FreeRTOS queues" );
    const auto freertos_pos = rendered.find( "freertos_profile" );
    ASSERT_NE( freertos_header_pos, std::string::npos );
    ASSERT_NE( freertos_pos, std::string::npos );
    EXPECT_LT( endless_pos, freertos_header_pos );
    EXPECT_LT( freertos_header_pos, freertos_pos );
    EXPECT_EQ( rendered.find( "freertos_profile", freertos_pos + 1u ), std::string::npos );
    const auto freertos_line = rendered.substr( freertos_pos, rendered.find( '\n', freertos_pos ) - freertos_pos );
    EXPECT_NE( freertos_line.find( "20.0" ), std::string::npos );
    vQueueDelete( freertos_queue );
#endif
}
