// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "test_common.h"
#include "src/active_components/console.h"
#include "soma/runtime/critical_section.h"
#include "soma/runtime/task_memory.h"
#include "soma/runtime/synchronization_semaphore.h"

#include <atomic>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace
{
    class Input: public I_input_stream
    {
    public:
        explicit Input( bool immediate = true, bool second = true, uint8_t key = 't' )
            : I_input_stream( "input" ), m_first( immediate ), m_second( second ), m_key( key ) {}
        Result_e read( Buffer<uint8_t>& buffer ) override
        {
            Critical_section_guard guard;
            reads.fetch_add( 1u );
            Result_e result = Result_e::wait;
            if( m_first )
            {
                m_first = false;
                buffer.insert( m_key );
                if( m_second )
                {
                    buffer.insert( 'm' );
                }
                result = Result_e::ready;
            }
            else
            {
                mp_pending = &buffer;
                waiting.store( true );
            }
            return result;
        }
        void request_read_cancellation() override {}
        void press()
        {
            Critical_section_guard guard;
            ASSERT( mp_pending != nullptr );
            mp_pending->insert( 't' );
            mp_pending = nullptr;
            guard.release();
            notify();
        }
        void notify_without_read() { notify(); }
        std::atomic<bool> waiting { false };
        std::atomic<unsigned> reads { 0u };
    private:
        bool m_first;
        bool m_second;
        uint8_t m_key;
        Buffer<uint8_t>* mp_pending = nullptr;
    };

    class Output: public I_output_stream
    {
    public:
        explicit Output( unsigned waits = 1u, bool unavailable_write = false, bool inline_write_completion = false,
                         bool wait_forward_after_first = false )
            : I_output_stream( "output" ), m_waits( waits ), m_unavailable_write( unavailable_write ),
              m_inline_write_completion( inline_write_completion ), m_wait_forward_after_first( wait_forward_after_first ) {}
        Result_e write( Buffer_view<uint8_t> data ) override
        {
            Result_e result = Result_e::ready;
            if( mp_console != nullptr )
            {
                Console* console = mp_console;
                mp_console = nullptr;
                static const uint8_t data[] = { 'W', 'R', 'T' };
                caller_waited.store( console->write( Buffer_view<uint8_t>( Array<const uint8_t>( data ) ) ) == Result_e::wait );
            }
            if( m_waits > 0u &&
                ( !m_wait_forward_after_first || m_waits > 1u ||
                  ( data.size() == 3u && std::memcmp( data.array().storage(), "WRT", 3u ) == 0 ) ) )
            {
                --m_waits;
                m_pending = data;
                waiting.store( true );
                waits_started.fetch_add( 1u );
                result = Result_e::wait;
            }
            else if( m_unavailable_write && data.size() == 3u &&
                     std::memcmp( data.array().storage(), "WRT", 3u ) == 0 )
            {
                m_unavailable_write = false;
                unavailable_writes.fetch_add( 1u );
                result = Result_e::unavailable;
            }
            else if( m_inline_write_completion && data.size() == 3u &&
                     std::memcmp( data.array().storage(), "WRT", 3u ) == 0 )
            {
                m_inline_write_completion = false;
                append( data );
                notify();
                result = Result_e::wait;
            }
            else
            {
                append( data );
            }
            return result;
        }
        void complete()
        {
            append( m_pending );
            m_pending = {};
            notify();
        }
        std::string contents()
        {
            Critical_section_guard guard;
            return m_data;
        }
        std::atomic<bool> waiting { false };
        std::atomic<bool> caller_waited { false };
        std::atomic<unsigned> waits_started { 0u };
        std::atomic<unsigned> unavailable_writes { 0u };
        void inject_write( Console& console ) { mp_console = &console; }
    private:
        void append( Buffer_view<uint8_t> data )
        {
            Critical_section_guard guard;
            m_data.append( reinterpret_cast<const char*>( data.array().storage() ), data.size() );
        }
        unsigned m_waits;
        bool m_unavailable_write;
        bool m_inline_write_completion;
        bool m_wait_forward_after_first;
        Console* mp_console = nullptr;
        Buffer_view<uint8_t> m_pending;
        std::string m_data;
    };

    class Inline_completion_output: public I_output_stream
    {
    public:
        Inline_completion_output() : I_output_stream( "inline output" ) {}

        Result_e write( Buffer_view<uint8_t> data ) override
        {
            bytes.fetch_add( data.size() );
            writes.fetch_add( 1u );
            notify();
            return Result_e::wait;
        }

        std::atomic<size_t> bytes { 0u };
        std::atomic<size_t> writes { 0u };
    };

    class Paused_notification: public Observer
    {
    public:
        Synchronization_semaphore release;
        std::atomic<bool> entered { false };
        std::atomic<bool> released { false };

    private:
        void notify_handler() override
        {
            entered.store( true );
            released.store( release.wait( 5000u ) );
        }
    };

    class Driver
    {
    public:
        Driver( Event_task& task, Event_task& io_task, Console& console, Output& output, Input& input,
                Event_task* writer_task = nullptr )
            : m_console( console ), m_output( output ), m_input( input ),
              m_write_event( writer_task != nullptr ? *writer_task : task, write_signal, *this, &Driver::write ),
              m_complete_event( io_task, complete_signal, *this, &Driver::complete ),
              m_input_event( io_task, input_signal, *this, &Driver::press ),
              m_done_event( task, console, *this, &Driver::done ) {}
        Signal write_signal;
        Signal complete_signal;
        Signal input_signal;
        std::atomic<bool> write_waited { false };
        std::atomic<bool> completed { false };
        std::atomic<bool> key_sent { false };
    private:
        void write()
        {
            static const uint8_t data[] = { 'W', 'R', 'T' };
            write_waited.store( m_console.write( Buffer_view<uint8_t>( Array<const uint8_t>( data ) ) ) == I_output_stream::Result_e::wait );
        }
        void complete() { m_output.complete(); }
        void press() { m_input.press(); key_sent.store( true ); }
        void done() { completed.store( true ); }
        Console& m_console;
        Output& m_output;
        Input& m_input;
        Task_event<Driver> m_write_event;
        Task_event<Driver> m_complete_event;
        Task_event<Driver> m_input_event;
        Task_event<Driver> m_done_event;
    };

    class Paused_output: public I_output_stream
    {
    public:
        explicit Paused_output( Result_e result, bool notify_ready = false, bool notify_wait = true )
            : I_output_stream( "paused output" ), m_result( result ), m_notify_ready( notify_ready ),
              m_notify_wait( notify_wait ) {}

        Result_e write( Buffer_view<uint8_t> data ) override
        {
            Result_e result = Result_e::ready;
            if( m_first && data.size() == 3u && std::memcmp( data.array().storage(), "WRT", 3u ) == 0 )
            {
                m_first = false;
                entered.store( true );
                const bool released = allow_completion.wait( 5000u );
                if( released )
                {
                    if( m_result != Result_e::unavailable )
                    {
                        append( data );
                    }
                    if( ( m_result == Result_e::wait && m_notify_wait ) || m_notify_ready )
                    {
                        notify();
                    }
                    completion_sent.store( true );
                    const bool returned = allow_return.wait( 5000u );
                    result = returned ? m_result : Result_e::unavailable;
                }
                else
                {
                    result = Result_e::unavailable;
                }
                raw_returned.store( true );
            }
            else
            {
                append( data );
            }
            return result;
        }

        std::string contents()
        {
            Critical_section_guard guard;
            return m_data;
        }
        void complete() { notify(); }

        Synchronization_semaphore allow_completion;
        Synchronization_semaphore allow_return;
        std::atomic<bool> entered { false };
        std::atomic<bool> completion_sent { false };
        std::atomic<bool> raw_returned { false };
    private:
        void append( Buffer_view<uint8_t> data )
        {
            Critical_section_guard guard;
            m_data.append( reinterpret_cast<const char*>( data.array().storage() ), data.size() );
        }
        Result_e m_result;
        bool m_notify_ready;
        bool m_notify_wait;
        bool m_first = true;
        std::string m_data;
    };

    class Race_driver
    {
    public:
        Race_driver( Event_task& task, Event_task& writer_task, Event_task& io_task, Console& console, Input& input )
            : m_console( console ), m_input( input ),
              m_write_event( writer_task, write_signal, *this, &Race_driver::write ),
              m_input_event( io_task, input_signal, *this, &Race_driver::press ),
              m_done_event( task, console, *this, &Race_driver::done ) {}

        Signal write_signal;
        Signal input_signal;
        std::atomic<bool> key_sent { false };
        std::atomic<bool> write_done { false };
        std::atomic<bool> completed { false };
        std::atomic<I_output_stream::Result_e> result { I_output_stream::Result_e::unavailable };
    private:
        void write()
        {
            static const uint8_t bytes[] = { 'W', 'R', 'T' };
            result.store( m_console.write( Buffer_view<uint8_t>( Array<const uint8_t>( bytes ) ) ) );
            write_done.store( true );
        }
        void press() { m_input.press(); key_sent.store( true ); }
        void done() { completed.store( true ); }
        Console& m_console;
        Input& m_input;
        Task_event<Race_driver> m_write_event;
        Task_event<Race_driver> m_input_event;
        Task_event<Race_driver> m_done_event;
    };

    class Task_probe
    {
    public:
        explicit Task_probe( Event_task& task ) : m_event( task, signal, *this, &Task_probe::on_event ) {}

        Signal signal;
        std::atomic<bool> observed { false };

    private:
        void on_event() { observed.store( true ); }
        Task_event<Task_probe> m_event;
    };
}

TEST( console, question_mark_shows_available_commands )
{
    alignas( std::max_align_t ) uint8_t storage[16384] {};
    Array<uint8_t> regions[] { Array<uint8_t>( storage ) };
    Ring_heap heap { Array<const Array<uint8_t>>( regions ) };
    heap.expose();
    Task_memory<8192> memory;
    Event_task task( "console_test", Task::Priority_e::high, memory );
    Input input( true, false, '?' );
    Output output( 0u );
    Console_task_profiler task_profiler( task );
    Memory_profiler memory_profiler;
    Console console( task, input, output, task_profiler, memory_profiler );

    task.start();
    const bool key_processed = wait_until_true( 1000u, [&]() { return input.reads.load() == 2u; } );
    task.stop();

    EXPECT_TRUE( key_processed );
    const std::string text = output.contents();
    EXPECT_NE( text.find( "? = show console usage" ), std::string::npos );
    EXPECT_NE( text.find( "t = task profiler" ), std::string::npos );
    EXPECT_NE( text.find( "m = memory profiler" ), std::string::npos );
    heap.hide();
}

TEST( console, report_holds_write_until_all_buffered_keys_are_processed )
{
    alignas( std::max_align_t ) uint8_t storage[16384] {};
    Array<uint8_t> regions[] { Array<uint8_t>( storage ) };
    Ring_heap heap { Array<const Array<uint8_t>>( regions ) };
    heap.expose();
    Task_memory<8192> memory;
    Task_memory<2048> io_memory;
    Event_task task( "console_test", Task::Priority_e::high, memory );
    Event_task io_task( "console_io", Task::Priority_e::high, io_memory );
    Input input;
    Output output;
    Console_task_profiler task_profiler( task );
    Memory_profiler memory_profiler;
    Console console( task, input, output, task_profiler, memory_profiler );
    Driver driver( task, io_task, console, output, input );
    output.inject_write( console );

    io_task.start();
    task.start();
    const bool report_waiting = wait_until_true( 1000u, [&]() { return output.waiting.load(); } );
    const bool caller_waiting = output.caller_waited.load();
    EXPECT_FALSE( driver.completed.load() );
    if( report_waiting )
    {
        driver.complete_signal.emit();
    }
    const bool caller_completed = wait_until_true( 1000u, [&]() { return driver.completed.load(); } );
    task.stop();
    io_task.stop();

    EXPECT_TRUE( report_waiting );
    EXPECT_TRUE( caller_waiting );
    EXPECT_TRUE( caller_completed );
    const std::string text = output.contents();
    EXPECT_NE( text.find( "Uptime:" ), std::string::npos );
    EXPECT_NE( text.find( "Heap Type" ), std::string::npos );
    EXPECT_LT( text.find( "Uptime:" ), text.find( "Heap Type" ) );
    EXPECT_LT( text.find( "Heap Type" ), text.find( "WRT" ) );
    heap.hide();
}

TEST( console, report_completion_does_not_finish_a_forwarded_write )
{
    alignas( std::max_align_t ) uint8_t storage[16384] {};
    Array<uint8_t> regions[] { Array<uint8_t>( storage ) };
    Ring_heap heap { Array<const Array<uint8_t>>( regions ) };
    heap.expose();
    Task_memory<8192> memory;
    Task_memory<2048> io_memory;
    Event_task task( "console_test", Task::Priority_e::high, memory );
    Event_task io_task( "console_io", Task::Priority_e::high, io_memory );
    Input input( true, false );
    Output output( 2u, false, false, true );
    Console_task_profiler task_profiler( task );
    Memory_profiler memory_profiler;
    Console console( task, input, output, task_profiler, memory_profiler );
    Driver driver( task, io_task, console, output, input );
    Task_probe probe( task );
    output.inject_write( console );

    io_task.start();
    task.start();
    const bool report_waiting = wait_until_true( 1000u, [&]() { return output.waits_started.load() == 1u; } );
    if( report_waiting )
    {
        driver.complete_signal.emit();
    }
    const bool caller_waiting = wait_until_true( 1000u, [&]() { return output.waits_started.load() == 2u; } );
    probe.signal.emit();
    const bool task_available = wait_until_true( 1000u, [&]() { return probe.observed.load(); } );
    EXPECT_FALSE( driver.completed.load() );
    if( caller_waiting )
    {
        driver.complete_signal.emit();
    }
    const bool completed = wait_until_true( 1000u, [&]() { return driver.completed.load(); } );
    task.stop();
    io_task.stop();

    EXPECT_TRUE( report_waiting );
    EXPECT_TRUE( output.caller_waited.load() );
    EXPECT_TRUE( caller_waiting );
    EXPECT_TRUE( task_available );
    EXPECT_TRUE( completed );
    EXPECT_NE( output.contents().find( "Uptime:" ), std::string::npos );
    EXPECT_NE( output.contents().find( "WRT" ), std::string::npos );
    heap.hide();
}

TEST( console, keypress_waits_for_in_flight_write_before_report )
{
    alignas( std::max_align_t ) uint8_t storage[16384] {};
    Array<uint8_t> regions[] { Array<uint8_t>( storage ) };
    Ring_heap heap { Array<const Array<uint8_t>>( regions ) };
    heap.expose();
    Task_memory<8192> memory;
    Task_memory<2048> io_memory;
    Event_task task( "console_test", Task::Priority_e::high, memory );
    Event_task io_task( "console_io", Task::Priority_e::high, io_memory );
    Input input( false );
    Output output( 2u );
    Console_task_profiler task_profiler( task );
    Memory_profiler memory_profiler;
    Console console( task, input, output, task_profiler, memory_profiler );
    Driver driver( task, io_task, console, output, input );

    io_task.start();
    task.start();
    const bool input_waiting = wait_until_true( 1000u, [&]() { return input.waiting.load(); } );
    driver.write_signal.emit();
    const bool caller_waiting = wait_until_true( 1000u, [&]() { return driver.write_waited.load(); } );
    if( input_waiting )
    {
        driver.input_signal.emit();
    }
    const bool key_sent = wait_until_true( 1000u, [&]() { return driver.key_sent.load(); } );
    EXPECT_EQ( input.reads.load(), 1u );
    EXPECT_FALSE( driver.completed.load() );
    EXPECT_TRUE( output.contents().empty() );
    if( caller_waiting )
    {
        driver.complete_signal.emit();
    }
    const bool report_waiting = wait_until_true( 1000u, [&]() { return output.waits_started.load() == 2u; } );
    EXPECT_EQ( input.reads.load(), 1u );
    EXPECT_FALSE( driver.completed.load() );
    EXPECT_EQ( output.contents(), "WRT" );
    if( report_waiting )
    {
        driver.complete_signal.emit();
    }
    const bool caller_completed = wait_until_true( 1000u, [&]() { return driver.completed.load(); } );
    task.stop();
    io_task.stop();

    EXPECT_TRUE( input_waiting );
    EXPECT_TRUE( caller_waiting );
    EXPECT_TRUE( key_sent );
    EXPECT_TRUE( report_waiting );
    EXPECT_TRUE( caller_completed );
    EXPECT_EQ( input.reads.load(), 2u );
    const std::string text = output.contents();
    EXPECT_EQ( text.find( "WRT" ), 0u );
    EXPECT_NE( text.find( "Uptime:" ), std::string::npos );
    heap.hide();
}

TEST( console, takeover_waits_until_raw_notification_finishes )
{
    alignas( std::max_align_t ) uint8_t storage[16384] {};
    Array<uint8_t> regions[] { Array<uint8_t>( storage ) };
    Ring_heap heap { Array<const Array<uint8_t>>( regions ) };
    heap.expose();
    Task_memory<8192> memory;
    Task_memory<2048> io_memory;
    Event_task task( "console_test", Task::Priority_e::high, memory );
    Event_task io_task( "console_io", Task::Priority_e::high, io_memory );
    Input input( false );
    Output output;
    Console_task_profiler task_profiler( task );
    Memory_profiler memory_profiler;
    Console console( task, input, output, task_profiler, memory_profiler );
    Driver driver( task, io_task, console, output, input );
    Paused_notification paused;
    output.subscribe( paused );

    io_task.start();
    task.start();
    const bool input_waiting = wait_until_true( 1000u, [&]() { return input.waiting.load(); } );
    driver.write_signal.emit();
    const bool caller_waiting = wait_until_true( 1000u, [&]() { return driver.write_waited.load(); } );
    if( input_waiting )
    {
        driver.input_signal.emit();
    }
    const bool key_sent = wait_until_true( 1000u, [&]() { return driver.key_sent.load(); } );
    if( caller_waiting )
    {
        driver.complete_signal.emit();
    }
    const bool notification_active = wait_until_true( 1000u, [&]() { return paused.entered.load(); } );
    EXPECT_EQ( output.contents(), "WRT" );
    EXPECT_EQ( input.reads.load(), 1u );
    EXPECT_FALSE( driver.completed.load() );
    paused.release.signal();
    const bool caller_completed = wait_until_true( 1000u, [&]() { return driver.completed.load(); } );
    task.stop();
    io_task.stop();
    output.unsubscribe( paused );

    EXPECT_TRUE( input_waiting );
    EXPECT_TRUE( caller_waiting );
    EXPECT_TRUE( key_sent );
    EXPECT_TRUE( notification_active );
    EXPECT_TRUE( paused.released.load() );
    EXPECT_TRUE( caller_completed );
    EXPECT_NE( output.contents().find( "Uptime:" ), std::string::npos );
    heap.hide();
}

TEST( console, discards_deferred_write_when_output_is_unavailable )
{
    alignas( std::max_align_t ) uint8_t storage[16384] {};
    Array<uint8_t> regions[] { Array<uint8_t>( storage ) };
    Ring_heap heap { Array<const Array<uint8_t>>( regions ) };
    heap.expose();
    Task_memory<8192> memory;
    Task_memory<2048> io_memory;
    Event_task task( "console_test", Task::Priority_e::high, memory );
    Event_task io_task( "console_io", Task::Priority_e::high, io_memory );
    Input input( true, false );
    Output output( 1u, true );
    Console_task_profiler task_profiler( task );
    Memory_profiler memory_profiler;
    Console console( task, input, output, task_profiler, memory_profiler );
    Driver driver( task, io_task, console, output, input );
    output.inject_write( console );

    io_task.start();
    task.start();
    const bool report_waiting = wait_until_true( 1000u, [&]() { return output.waiting.load(); } );
    const bool caller_waiting = output.caller_waited.load();
    if( report_waiting )
    {
        driver.complete_signal.emit();
    }
    const bool caller_completed = wait_until_true( 1000u, [&]() { return driver.completed.load(); } );
    task.stop();
    io_task.stop();

    EXPECT_TRUE( report_waiting );
    EXPECT_TRUE( caller_waiting );
    EXPECT_TRUE( caller_completed );
    EXPECT_EQ( output.unavailable_writes.load(), 1u );
    const std::string text = output.contents();
    EXPECT_NE( text.find( "Uptime:" ), std::string::npos );
    EXPECT_EQ( text.find( "WRT" ), std::string::npos );
    heap.hide();
}

TEST( console, streams_reports_larger_than_the_old_buffer )
{
    alignas( std::max_align_t ) uint8_t storage[16384] {};
    Array<uint8_t> regions[] { Array<uint8_t>( storage ) };
    Ring_heap heap { Array<const Array<uint8_t>>( regions ) };
    heap.expose();
    std::vector<std::unique_ptr<Queue_profile_record>> queues;
    for( size_t i = 0u; i < 120u; ++i )
    {
        queues.emplace_back( std::make_unique<Queue_profile_record>( "queue", 1u, 32u ) );
    }
    Task_memory<8192> memory;
    Event_task task( "console_test", Task::Priority_e::high, memory );
    Input input( true, false, 'm' );
    Output output( 0u );
    Console_task_profiler task_profiler( task );
    Memory_profiler memory_profiler;
    Console console( task, input, output, task_profiler, memory_profiler );

    task.start();
    const bool finished = wait_until_true( 1000u, [&]() {
        const std::string text = output.contents();
        const auto endless_header = text.find( "SOMA Endless Queue Name" );
        return text.size() > 8192u && endless_header != std::string::npos &&
               text.find( "console", endless_header ) != std::string::npos;
    } );
    task.stop();

    EXPECT_TRUE( finished );
    EXPECT_GT( output.contents().size(), 8192u );
    heap.hide();
}

TEST( console, blocking_completions_do_not_accumulate_in_the_event_queue )
{
    alignas( std::max_align_t ) uint8_t storage[16384] {};
    Array<uint8_t> regions[] { Array<uint8_t>( storage ) };
    Ring_heap heap { Array<const Array<uint8_t>>( regions ) };
    heap.expose();
    std::vector<std::unique_ptr<Queue_profile_record>> queues;
    for( size_t i = 0u; i < 120u; ++i )
    {
        queues.emplace_back( std::make_unique<Queue_profile_record>( "queue", 1u, 32u ) );
    }
    Task_memory<8192> memory;
    Event_task task( "console_test", Task::Priority_e::high, memory );
    Input input( true, false, 'm' );
    Inline_completion_output output;
    Console_task_profiler task_profiler( task );
    Memory_profiler memory_profiler;
    Console console( task, input, output, task_profiler, memory_profiler );
    const Queue_profile_record* events = Queue_profile_record::find_object( "console" );

    task.start();
    const bool finished = wait_until_true( 1000u, [&]() { return input.reads.load() == 2u; } );
    task.stop();

    EXPECT_TRUE( finished );
    EXPECT_GT( output.bytes.load(), 8192u );
    EXPECT_GT( output.writes.load(), 20u );
    EXPECT_NE( events, nullptr );
    if( events != nullptr )
    {
        EXPECT_LE( events->peak_cnt(), 2u );
    }
    heap.hide();
}

TEST( console, input_notifications_are_ignored_during_keypress_and_restored_afterward )
{
    alignas( std::max_align_t ) uint8_t storage[16384] {};
    Array<uint8_t> regions[] { Array<uint8_t>( storage ) };
    Ring_heap heap { Array<const Array<uint8_t>>( regions ) };
    heap.expose();
    Task_memory<8192> memory;
    Task_memory<2048> io_memory;
    Event_task task( "console_test", Task::Priority_e::high, memory );
    Event_task io_task( "console_io", Task::Priority_e::high, io_memory );
    Input input( true, false );
    Output output;
    Console_task_profiler task_profiler( task );
    Memory_profiler memory_profiler;
    Console console( task, input, output, task_profiler, memory_profiler );
    Driver driver( task, io_task, console, output, input );

    io_task.start();
    task.start();
    const bool report_waiting = wait_until_true( 1000u, [&]() { return output.waiting.load(); } );
    const size_t heap_before = heap.statistics().occupied_B;
    if( report_waiting )
    {
        for( size_t i = 0u; i < 50u; ++i )
        {
            input.notify_without_read();
        }
    }
    const size_t heap_after = heap.statistics().occupied_B;
    if( report_waiting )
    {
        driver.complete_signal.emit();
    }
    const bool rearmed = wait_until_true( 1000u, [&]() { return input.reads.load() == 2u; } );
    if( rearmed )
    {
        driver.input_signal.emit();
    }
    const bool second_processed = wait_until_true( 1000u, [&]() {
        return driver.key_sent.load() && input.reads.load() == 3u;
    } );
    task.stop();
    io_task.stop();

    EXPECT_TRUE( report_waiting );
    EXPECT_EQ( heap_after, heap_before );
    EXPECT_TRUE( rearmed );
    EXPECT_TRUE( second_processed );
    const std::string text = output.contents();
    const auto first_report = text.find( "Uptime:" );
    EXPECT_NE( first_report, std::string::npos );
    if( first_report != std::string::npos )
    {
        EXPECT_NE( text.find( "Uptime:", first_report + 1u ), std::string::npos );
    }
    heap.hide();
}

TEST( console, unhandled_key_releases_output_for_a_later_write )
{
    alignas( std::max_align_t ) uint8_t storage[16384] {};
    Array<uint8_t> regions[] { Array<uint8_t>( storage ) };
    Ring_heap heap { Array<const Array<uint8_t>>( regions ) };
    heap.expose();
    Task_memory<8192> memory;
    Task_memory<2048> io_memory;
    Event_task task( "console_test", Task::Priority_e::high, memory );
    Event_task io_task( "console_io", Task::Priority_e::high, io_memory );
    Input input( true, false, 'x' );
    Output output( 0u );
    Console_task_profiler task_profiler( task );
    Memory_profiler memory_profiler;
    Console console( task, input, output, task_profiler, memory_profiler );
    Driver driver( task, io_task, console, output, input );

    task.start();
    const bool key_processed = wait_until_true( 1000u, [&]() { return input.reads.load() == 2u; } );
    driver.write_signal.emit();
    const bool completed = wait_until_true( 1000u, [&]() { return driver.completed.load(); } );
    task.stop();

    EXPECT_TRUE( key_processed );
    EXPECT_TRUE( completed );
    EXPECT_EQ( output.contents(), "WRT" );
    heap.hide();
}

TEST( console, accepts_a_write_from_another_task_while_active )
{
    alignas( std::max_align_t ) uint8_t storage[16384] {};
    Array<uint8_t> regions[] { Array<uint8_t>( storage ) };
    Ring_heap heap { Array<const Array<uint8_t>>( regions ) };
    heap.expose();
    Task_memory<8192> memory;
    Task_memory<2048> io_memory;
    Task_memory<2048> writer_memory;
    Event_task task( "console_test", Task::Priority_e::high, memory );
    Event_task io_task( "console_io", Task::Priority_e::high, io_memory );
    Event_task writer_task( "console_writer", Task::Priority_e::high, writer_memory );
    Input input( true, false );
    Output output;
    Console_task_profiler task_profiler( task );
    Memory_profiler memory_profiler;
    Console console( task, input, output, task_profiler, memory_profiler );
    Driver driver( task, io_task, console, output, input, &writer_task );

    io_task.start();
    writer_task.start();
    task.start();
    const bool report_waiting = wait_until_true( 1000u, [&]() { return output.waiting.load(); } );
    const size_t heap_before_write = heap.statistics().occupied_B;
    if( report_waiting )
    {
        driver.write_signal.emit();
    }
    const bool caller_waiting = wait_until_true( 1000u, [&]() { return driver.write_waited.load(); } );
    const size_t heap_after_write = heap.statistics().occupied_B;
    EXPECT_FALSE( driver.completed.load() );
    if( report_waiting )
    {
        driver.complete_signal.emit();
    }
    const bool caller_completed = wait_until_true( 1000u, [&]() { return driver.completed.load(); } );
    task.stop();
    writer_task.stop();
    io_task.stop();

    EXPECT_TRUE( report_waiting );
    EXPECT_TRUE( caller_waiting );
    EXPECT_TRUE( caller_completed );
    EXPECT_GT( heap_after_write, heap_before_write );
    const std::string text = output.contents();
    EXPECT_LT( text.find( "Uptime:" ), text.find( "WRT" ) );
    heap.hide();
}

TEST( console, queues_an_idle_write_until_the_event_task_runs )
{
    alignas( std::max_align_t ) uint8_t storage[16384] {};
    Array<uint8_t> regions[] { Array<uint8_t>( storage ) };
    Ring_heap heap { Array<const Array<uint8_t>>( regions ) };
    heap.expose();
    Task_memory<8192> memory;
    Task_memory<2048> io_memory;
    Event_task task( "console_test", Task::Priority_e::high, memory );
    Event_task io_task( "console_io", Task::Priority_e::high, io_memory );
    Input input( false );
    Output output( 0u );
    Console_task_profiler task_profiler( task );
    Memory_profiler memory_profiler;
    Console console( task, input, output, task_profiler, memory_profiler );
    Driver driver( task, io_task, console, output, input );
    static const uint8_t data[] = { 'W', 'R', 'T' };
    const auto result = console.write( Buffer_view<uint8_t>( Array<const uint8_t>( data ) ) );

    EXPECT_EQ( result, I_output_stream::Result_e::wait );
    EXPECT_TRUE( output.contents().empty() );
    task.start();
    const bool completed = wait_until_true( 1000u, [&]() { return driver.completed.load(); } );
    task.stop();

    EXPECT_TRUE( completed );
    EXPECT_EQ( output.contents(), "WRT" );
    heap.hide();
}

TEST( console, starts_input_while_a_prestart_write_is_in_progress )
{
    alignas( std::max_align_t ) uint8_t storage[16384] {};
    Array<uint8_t> regions[] { Array<uint8_t>( storage ) };
    Ring_heap heap { Array<const Array<uint8_t>>( regions ) };
    heap.expose();
    Task_memory<8192> memory;
    Task_memory<2048> io_memory;
    Event_task task( "console_test", Task::Priority_e::high, memory );
    Event_task io_task( "console_io", Task::Priority_e::high, io_memory );
    Input input( true, false );
    Output output;
    Console_task_profiler task_profiler( task );
    Memory_profiler memory_profiler;
    Console console( task, input, output, task_profiler, memory_profiler );
    Driver driver( task, io_task, console, output, input );
    static const uint8_t data[] = { 'W', 'R', 'T' };
    const auto result = console.write( Buffer_view<uint8_t>( Array<const uint8_t>( data ) ) );

    io_task.start();
    task.start();
    const bool output_waiting = wait_until_true( 1000u, [&]() { return output.waiting.load(); } );
    const bool input_started = wait_until_true( 1000u, [&]() { return input.reads.load() >= 1u; } );
    if( output_waiting )
    {
        driver.complete_signal.emit();
    }
    const bool completed = wait_until_true( 1000u, [&]() { return driver.completed.load(); } );
    const bool report_finished = wait_until_true( 1000u, [&]() { return input.reads.load() >= 2u; } );
    task.stop();
    io_task.stop();

    EXPECT_EQ( result, I_output_stream::Result_e::wait );
    EXPECT_TRUE( output_waiting );
    EXPECT_TRUE( input_started );
    EXPECT_TRUE( completed );
    EXPECT_TRUE( report_finished );
    EXPECT_EQ( output.contents().find( "WRT" ), 0u );
    EXPECT_NE( output.contents().find( "Uptime:" ), std::string::npos );
    heap.hide();
}

TEST( console, accepts_a_new_write_after_completion )
{
    alignas( std::max_align_t ) uint8_t storage[16384] {};
    Array<uint8_t> regions[] { Array<uint8_t>( storage ) };
    Ring_heap heap { Array<const Array<uint8_t>>( regions ) };
    heap.expose();
    Task_memory<8192> memory;
    Task_memory<2048> io_memory;
    Event_task task( "console_test", Task::Priority_e::high, memory );
    Event_task io_task( "console_io", Task::Priority_e::high, io_memory );
    Input input( false );
    Output output( 0u );
    Console_task_profiler task_profiler( task );
    Memory_profiler memory_profiler;
    Console console( task, input, output, task_profiler, memory_profiler );
    Driver driver( task, io_task, console, output, input );

    task.start();
    driver.write_signal.emit();
    const bool first_completed = wait_until_true( 1000u, [&]() { return driver.completed.load(); } );
    bool second_completed = false;
    if( first_completed )
    {
        driver.completed.store( false );
        driver.write_signal.emit();
        second_completed = wait_until_true( 1000u, [&]() { return driver.completed.load(); } );
    }
    task.stop();

    EXPECT_TRUE( first_completed );
    EXPECT_TRUE( second_completed );
    EXPECT_EQ( output.contents(), "WRTWRT" );
    heap.hide();
}

TEST( console, event_task_remains_available_during_forwarded_write )
{
    alignas( std::max_align_t ) uint8_t storage[16384] {};
    Array<uint8_t> regions[] { Array<uint8_t>( storage ) };
    Ring_heap heap { Array<const Array<uint8_t>>( regions ) };
    heap.expose();
    Task_memory<8192> memory;
    Task_memory<2048> io_memory;
    Event_task task( "console_test", Task::Priority_e::high, memory );
    Event_task io_task( "console_io", Task::Priority_e::high, io_memory );
    Input input( false );
    Output output;
    Console_task_profiler task_profiler( task );
    Memory_profiler memory_profiler;
    Console console( task, input, output, task_profiler, memory_profiler );
    Driver driver( task, io_task, console, output, input );
    Task_probe probe( task );

    io_task.start();
    task.start();
    driver.write_signal.emit();
    const bool waiting = wait_until_true( 1000u, [&]() { return output.waiting.load(); } );
    probe.signal.emit();
    const bool task_available = wait_until_true( 1000u, [&]() { return probe.observed.load(); } );
    EXPECT_FALSE( driver.completed.load() );
    if( waiting )
    {
        driver.complete_signal.emit();
    }
    const bool completed = wait_until_true( 1000u, [&]() { return driver.completed.load(); } );
    task.stop();
    io_task.stop();

    EXPECT_TRUE( waiting );
    EXPECT_TRUE( task_available );
    EXPECT_TRUE( completed );
    heap.hide();
}

namespace
{
    void exercise_input_during_forward( I_output_stream::Result_e raw_result, bool notify_wait = true )
    {
        alignas( std::max_align_t ) uint8_t storage[16384] {};
        Array<uint8_t> regions[] { Array<uint8_t>( storage ) };
        Ring_heap heap { Array<const Array<uint8_t>>( regions ) };
        heap.expose();
        Task_memory<8192> memory;
        Task_memory<2048> writer_memory;
        Task_memory<2048> io_memory;
        Event_task task( "console_test", Task::Priority_e::high, memory );
        Event_task writer_task( "console_writer", Task::Priority_e::high, writer_memory );
        Event_task io_task( "console_io", Task::Priority_e::high, io_memory );
        Input input( false );
        Paused_output output( raw_result, false, notify_wait );
        Console_task_profiler task_profiler( task );
        Memory_profiler memory_profiler;
        Console console( task, input, output, task_profiler, memory_profiler );
        Race_driver driver( task, writer_task, io_task, console, input );

        writer_task.start();
        io_task.start();
        task.start();
        const bool input_waiting = wait_until_true( 1000u, [&]() { return input.waiting.load(); } );
        driver.write_signal.emit();
        const bool caller_returned = wait_until_true( 1000u, [&]() { return driver.write_done.load(); } );
        const bool forwarding = wait_until_true( 1000u, [&]() { return output.entered.load(); } );
        if( input_waiting )
        {
            driver.input_signal.emit();
        }
        const bool key_sent = wait_until_true( 1000u, [&]() { return driver.key_sent.load(); } );
        EXPECT_TRUE( output.contents().empty() );
        EXPECT_EQ( input.reads.load(), 1u );
        EXPECT_FALSE( driver.completed.load() );

        output.allow_completion.signal();
        const bool completion_sent = wait_until_true( 1000u, [&]() { return output.completion_sent.load(); } );
        const char* expected = raw_result == I_output_stream::Result_e::unavailable ? "" : "WRT";
        EXPECT_EQ( output.contents(), expected );
        EXPECT_FALSE( driver.completed.load() );

        output.allow_return.signal();
        const bool raw_returned = wait_until_true( 1000u, [&]() { return output.raw_returned.load(); } );
        if( raw_result == I_output_stream::Result_e::wait && !notify_wait )
        {
            output.complete();
        }
        const bool report_done = wait_until_true( 1000u, [&]() { return output.contents().find( "Uptime:" ) != std::string::npos; } );
        const bool caller_completed = wait_until_true( 1000u, [&]() { return driver.completed.load(); } );
        task.stop();
        writer_task.stop();
        io_task.stop();

        EXPECT_TRUE( input_waiting );
        EXPECT_TRUE( caller_returned );
        EXPECT_TRUE( forwarding );
        EXPECT_TRUE( key_sent );
        EXPECT_TRUE( completion_sent );
        EXPECT_TRUE( raw_returned );
        EXPECT_TRUE( report_done );
        EXPECT_TRUE( caller_completed );
        EXPECT_EQ( driver.result.load(), I_output_stream::Result_e::wait );
        if( raw_result == I_output_stream::Result_e::unavailable )
        {
            EXPECT_EQ( output.contents().find( "WRT" ), std::string::npos );
        }
        else
        {
            EXPECT_EQ( output.contents().find( "WRT" ), 0u );
        }
        heap.hide();
    }
}

TEST( console, queued_write_holds_input_until_a_ready_raw_write_finishes )
{
    exercise_input_during_forward( I_output_stream::Result_e::ready );
}

TEST( console, queued_write_handles_inline_raw_completion )
{
    exercise_input_during_forward( I_output_stream::Result_e::wait );
}

TEST( console, queued_write_discards_unavailable_output_after_input )
{
    exercise_input_during_forward( I_output_stream::Result_e::unavailable );
}

TEST( console, queued_write_waits_for_asynchronous_raw_completion )
{
    exercise_input_during_forward( I_output_stream::Result_e::wait, false );
}
TEST( console, deferred_write_handles_completion_inside_raw_write )
{
    alignas( std::max_align_t ) uint8_t storage[16384] {};
    Array<uint8_t> regions[] { Array<uint8_t>( storage ) };
    Ring_heap heap { Array<const Array<uint8_t>>( regions ) };
    heap.expose();
    Task_memory<8192> memory;
    Task_memory<2048> io_memory;
    Event_task task( "console_test", Task::Priority_e::high, memory );
    Event_task io_task( "console_io", Task::Priority_e::high, io_memory );
    Input input( true, false );
    Output output( 1u, false, true );
    Console_task_profiler task_profiler( task );
    Memory_profiler memory_profiler;
    Console console( task, input, output, task_profiler, memory_profiler );
    Driver driver( task, io_task, console, output, input );
    output.inject_write( console );

    io_task.start();
    task.start();
    const bool report_waiting = wait_until_true( 1000u, [&]() { return output.waiting.load(); } );
    const bool caller_waiting = output.caller_waited.load();
    if( report_waiting )
    {
        driver.complete_signal.emit();
    }
    const bool caller_completed = wait_until_true( 1000u, [&]() { return driver.completed.load(); } );
    task.stop();
    io_task.stop();

    EXPECT_TRUE( report_waiting );
    EXPECT_TRUE( caller_waiting );
    EXPECT_TRUE( caller_completed );
    const std::string text = output.contents();
    EXPECT_LT( text.find( "Uptime:" ), text.find( "WRT" ) );
    EXPECT_EQ( text.rfind( "WRT" ), text.size() - 3u );
    heap.hide();
}
