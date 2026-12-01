// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef SOMA_I_SINGLE_PRODUCER_QUEUE_H_
#define SOMA_I_SINGLE_PRODUCER_QUEUE_H_

#include "soma/containers/i_bounded_queue.h"

namespace SOMA
{
    template<typename T>
    class I_single_producer_queue: public virtual I_bounded_queue<T>
    {
    public:
        // Returns a contiguous buffer of writable item slots without copying.
        // It may be empty or contain multiple slots; wrapping can limit its size.
        // Producer access must be exclusive until place() completes.
        virtual Buffer<T> get_space( void ) const = 0;
        virtual void place( size_t items_cnt ) = 0;
    };
} // namespace SOMA

#endif // I_SINGLE_PRODUCER_QUEUE_H_
