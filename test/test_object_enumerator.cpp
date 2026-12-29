// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "test_common.h"

#include "soma/i_object_enumerator.h"
#include "soma/runtime/b_application.h"
#include "soma/runtime/task_memory.h"

#include <memory>
#include <vector>

namespace
{
    class Enumerator_probe: public SOMA::I_object_enumerator<Enumerator_probe>
    {
    public:
        explicit Enumerator_probe( int id )
            : m_id( id )
        {
        }

        int id() const { return m_id; }

    private:
        int m_id;
    };

    std::vector<int> enumerator_ids()
    {
        std::vector<int> ids;

        for( const Enumerator_probe& probe: Enumerator_probe::objects() )
        {
            ids.push_back( probe.id() );
        }

        return ids;
    }

    struct Test_platform {};

    class Waiting_task: public SOMA::Task
    {
    public:
        explicit Waiting_task( SOMA::B_task_memory& memory )
            : Task( "application task", Priority_e::normal, memory )
        {
        }

    private:
        void loop_iteration() override
        {
            wait_task_notification();
        }
    };

    class Test_application: public SOMA::B_application<Test_platform>
    {
    public:
        Test_application()
            : B_application( "enumerator test" ),
              task( memory )
        {
        }

        SOMA::Task_memory<2048u> memory;
        Waiting_task task;
    };
}

TEST( object_enumerator, removes_individual_objects_and_preserves_order )
{
    auto first = std::make_unique<Enumerator_probe>( 1 );
    auto middle = std::make_unique<Enumerator_probe>( 2 );
    auto last = std::make_unique<Enumerator_probe>( 3 );

    EXPECT_EQ( enumerator_ids(), ( std::vector<int> { 1, 2, 3 } ) );

    middle.reset();
    EXPECT_EQ( enumerator_ids(), ( std::vector<int> { 1, 3 } ) );

    auto appended = std::make_unique<Enumerator_probe>( 4 );
    EXPECT_EQ( enumerator_ids(), ( std::vector<int> { 1, 3, 4 } ) );

    first.reset();
    EXPECT_EQ( enumerator_ids(), ( std::vector<int> { 3, 4 } ) );

    last.reset();
    EXPECT_EQ( enumerator_ids(), ( std::vector<int> { 4 } ) );

    appended.reset();
    EXPECT_TRUE( enumerator_ids().empty() );
}

TEST( application, launch_skips_already_started_tasks )
{
    SOMA::Task* const supervisor = SOMA::Task::find_object( "log_streamer" );
    ASSERT_NE( supervisor, nullptr );
    ASSERT_TRUE( supervisor->is_started() );

    {
        Test_application application;
        application.launch();

        EXPECT_TRUE( supervisor->is_started() );
        EXPECT_TRUE( application.task.is_started() );
    }

    EXPECT_TRUE( supervisor->is_started() );
    EXPECT_EQ( SOMA::Task::find_object( "log_streamer" ), supervisor );
}
