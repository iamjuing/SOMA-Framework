// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "test_common.h"

#include "soma/time.h"

TEST( time, stamp_saturates_elapsed_and_remaining_intervals )
{
    const SOMA::Time::Stamp start = SOMA::Time::Stamp::now();
    const SOMA::Time::Stamp deadline = SOMA::Time::Stamp::after_ms( 1000u );

    EXPECT_EQ( start.elapsed_since_ms( deadline ), 0u );
    EXPECT_GT( deadline.elapsed_since_ms( start ), 0u );
    EXPECT_EQ( deadline.elapsed_ms(), 0u );
    EXPECT_GT( deadline.remaining_ms(), 0u );
    EXPECT_FALSE( deadline.passed() );
    EXPECT_LE( start.timestamp_ms(), deadline.timestamp_ms() );
}

TEST( time, stamp_saturates_deadline_at_uint64_max )
{
    const SOMA::Time::Stamp deadline = SOMA::Time::Stamp::after_ms( UINT64_MAX );

    EXPECT_EQ( deadline.timestamp_ms(), UINT64_MAX );
    EXPECT_FALSE( deadline.passed() );
}
