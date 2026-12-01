// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef SOMA_I_BOUNDED_QUEUE_H_
#define SOMA_I_BOUNDED_QUEUE_H_

#include "soma/containers/i_queue.h"

namespace SOMA
{
    template<typename T>
    class I_bounded_queue: public I_queue<T>
    {
    public:
        virtual bool is_full( void ) const = 0;

        virtual size_t space( void ) const = 0;

        // Bounded queue state signalling interface
        virtual Signal& space_available_signal( void ) = 0;  // on pop() from a full queue

        virtual Signal& queue_full_signal( void ) = 0;       // on push() to a full queue
    };
} // namespace SOMA

#endif // I_BOUNDED_QUEUE_H_
