// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef SOMA_I_SINGLE_CONSUMER_QUEUE_H_
#define SOMA_I_SINGLE_CONSUMER_QUEUE_H_

#include "soma/containers/i_bounded_queue.h"

namespace SOMA
{
    template<typename T>
    class I_single_consumer_queue: public virtual I_bounded_queue<T>
    {
    public:
        // Returns a contiguous view of readable items without copying.
        // It may be empty or contain multiple items; wrapping can limit its size.
        // Consumer access must be exclusive until displace() completes.
        virtual Buffer_view<T> view_items( void ) const = 0;
        virtual void displace( size_t items_cnt ) = 0;
    };
} // namespace SOMA

#endif // I_SINGLE_CONSUMER_QUEUE_H_
