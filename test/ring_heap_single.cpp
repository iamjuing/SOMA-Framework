// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "gtest/gtest.h"
#include "soma/runtime/ring_heap.h"
#include <cstdint>
using namespace SOMA;

namespace
{
    alignas( std::max_align_t ) uint8_t memory[513];
    Array<uint8_t> region[] { { Array<uint8_t>{ memory + 1, 512 } } };
} // namespace

TEST( ring_heap_single, unaligned_region_exact_fit_and_wrap )
{
    static Ring_heap heap { Array<const Array<uint8_t>>{ region } };
    auto initial = heap.statistics();
    EXPECT_LT( initial.capacity_B, 512u );
    void* p = heap.allocate( 1 );
    ASSERT_NE( p, nullptr );
    EXPECT_EQ( reinterpret_cast<uintptr_t>( p ) % alignof( std::max_align_t ), 0u );
    const size_t block = heap.statistics().occupied_B;
    const size_t header = block - alignof( std::max_align_t );
    heap.deallocate( p );
    // An empty ring wraps even when the skipped tail and block exceed capacity.
    p = heap.allocate( initial.capacity_B - header );
    ASSERT_NE( p, nullptr );
    EXPECT_EQ( heap.statistics().occupied_B, initial.capacity_B );
    EXPECT_EQ( heap.allocate( 1 ), nullptr );
    heap.deallocate( p );
    EXPECT_EQ( heap.statistics().occupied_B, 0u );
}
