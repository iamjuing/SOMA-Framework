// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef SOMA_I_QUEUE_H_
#define SOMA_I_QUEUE_H_

#include "soma/containers/buffer.h"
#include "soma/containers/queue_profile_record.h"

namespace SOMA
{
    class Signal;

    template<typename T>
    class I_queue
    {
    public:
        virtual const Queue_profile_record& profile( void ) const = 0;

        virtual size_t size( void ) const = 0;
        virtual bool is_empty( void ) const = 0;

        virtual bool push( const T& item ) = 0;
        virtual size_t push( Buffer_view<T> data ) = 0;

        virtual bool pop( T& out_item ) = 0;
        virtual size_t pop( Buffer<T>& out_buffer ) = 0;

        virtual Signal& queue_empty_signal( void ) = 0;     // on removal of the last item
        virtual Signal& items_available_signal( void ) = 0; // on push to an empty queue
    };
}

#endif // SOMA_I_QUEUE_H_
