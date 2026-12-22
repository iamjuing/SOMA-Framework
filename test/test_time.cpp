// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "test_common.h"

#include "soma/time/stamp.h"

TEST( time, stamp_saturates_elapsed_and_remaining_intervals )
{
    const SOMA::Time::Stamp start_ts = SOMA::Time::Stamp::now();
    const SOMA::Time::Stamp deadline_ts = SOMA::Time::Stamp::now_plus_ms( 1000u );

    EXPECT_EQ( start_ts.time_elapsed_since_ms( deadline_ts ), 0u );
    EXPECT_GT( deadline_ts.time_elapsed_since_ms( start_ts ), 0u );
    EXPECT_EQ( deadline_ts.time_elapsed_ms(), 0u );
    EXPECT_GT( deadline_ts.time_remaining_ms(), 0u );
    EXPECT_FALSE( deadline_ts.passed() );
    EXPECT_TRUE( start_ts.passed() );
    EXPECT_EQ( start_ts.time_remaining_ms(), 0u );
}

TEST( time, stamp_advances_from_supplied_base )
{
    using SOMA::Time::Stamp;

    constexpr Stamp epoch_ts;
    EXPECT_EQ( epoch_ts.time_ms(), 0u );

    auto base_ts = epoch_ts;
    base_ts.advance_by_ms( 100u );
    const auto deadline_ts = Stamp::advanced_from_ms( base_ts, 500u );

    EXPECT_EQ( base_ts.time_ms(), 100u );
    EXPECT_EQ( deadline_ts.time_ms(), 600u );
    EXPECT_LE( base_ts, deadline_ts );
    EXPECT_GE( deadline_ts, base_ts );
    EXPECT_FALSE( deadline_ts <= base_ts );
    EXPECT_FALSE( base_ts >= deadline_ts );

    base_ts.advance_by_ms( 500u );
    EXPECT_EQ( base_ts, deadline_ts );
    EXPECT_LE( base_ts, deadline_ts );
    EXPECT_GE( base_ts, deadline_ts );
}

TEST( time, stamp_saturates_deadline_at_uint64_max )
{
    using SOMA::Time::Stamp;

    const auto deadline_ts = Stamp::now_plus_ms( UINT64_MAX );
    EXPECT_EQ( deadline_ts.time_ms(), UINT64_MAX );
    EXPECT_FALSE( deadline_ts.passed() );

    auto base_ts = Stamp::advanced_from_ms( Stamp {}, UINT64_MAX - 1u );
    EXPECT_EQ( Stamp::advanced_from_ms( base_ts, 2u ).time_ms(), UINT64_MAX );
    base_ts.advance_by_ms( 2u );
    EXPECT_EQ( base_ts, deadline_ts );
}
