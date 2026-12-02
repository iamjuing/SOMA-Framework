// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef SOMA_QUEUE_ENDLESS_H_
#define SOMA_QUEUE_ENDLESS_H_

#include <cstddef>
#include <new>

#include "soma/containers/i_queue.h"
#include "soma/containers/queue_profile_record.h"
#include "soma/runtime/critical_section.h"
#include "soma/runtime/ring_heap.h"
#include "soma/runtime/signal.h"

namespace SOMA
{

    /// @brief Thread-safe queue backed by a Ring_heap.
    ///        It can grow without bound until the heap is exhausted and thus is suitable for
    ///        short-lived data like e.g. state machine events.
    template<typename T>
    class Queue_endless: public I_queue<T>
    {
    public:
        explicit Queue_endless( String_view name = "unnamed" );
        explicit Queue_endless( Ring_heap& heap );
        Queue_endless( String_view name, Ring_heap& heap );
        virtual ~Queue_endless();

        Queue_endless( const Queue_endless& ) = delete;
        Queue_endless& operator=( const Queue_endless& ) = delete;
        Queue_endless( Queue_endless&& ) = delete;
        Queue_endless& operator=( Queue_endless&& ) = delete;

        const Queue_profile_record& profile( void ) const override;
        size_t size( void ) const override;
        bool is_empty( void ) const override;

        bool push( const T& item ) override;
        size_t push( Buffer_view<T> data ) override;

        bool pop( T& out_item ) override;
        size_t pop( Buffer<T>& out_buffer ) override;

        Signal& queue_empty_signal( void ) override;
        Signal& items_available_signal( void ) override;

    private:
        struct Node_t
        {
            Node_t* next;
            T value;
        };

        static_assert( alignof( Node_t ) <= alignof( std::max_align_t ),
                       "Ring_heap cannot store over-aligned queue nodes" );

        static Ring_heap& exposed_heap( void );

        Node_t* make_node( const T& item );
        void destroy( Node_t* node );

        void publish( Node_t* first,
                      Node_t* last,
                      size_t count );
        Node_t* detach( bool& became_empty );

        Queue_profile_record m_profile;
        Ring_heap& m_heap;
        Node_t* m_head = nullptr;
        Node_t* m_tail = nullptr;
        size_t m_size = 0u;
        Signal m_queue_empty_signal;
        Signal m_items_available_signal;
    };

    template<typename T>
    inline Ring_heap& Queue_endless<T>::exposed_heap( void )
    {
        Ring_heap* const p_heap = Ring_heap::get_exposed();
        ASSERT( p_heap != nullptr );

        return *p_heap;
    }

    template<typename T>
    inline Queue_endless<T>::Queue_endless( String_view name )
        : Queue_endless( name, exposed_heap() )
    {
        // intentionally empty
    }

    template<typename T>
    inline Queue_endless<T>::Queue_endless( Ring_heap& heap )
        : Queue_endless( "unnamed", heap )
    {
        // intentionally empty
    }

    template<typename T>
    inline Queue_endless<T>::Queue_endless( String_view name, Ring_heap& heap )
        : m_profile( name, sizeof( T ), 0u ),
          m_heap( heap )
    {
        // intentionally empty
    }

    template<typename T>
    inline Queue_endless<T>::~Queue_endless()
    {
        Node_t* node = m_head;
        while( node != nullptr )
        {
            Node_t* next = node->next;

            destroy( node );
            node = next;
        }
    }

    template<typename T>
    inline const Queue_profile_record& Queue_endless<T>::profile( void ) const
    {
        return m_profile;
    }

    template<typename T>
    inline size_t Queue_endless<T>::size( void ) const
    {
        Critical_section_guard guard;

        return m_size;
    }

    template<typename T>
    inline bool Queue_endless<T>::is_empty( void ) const
    {
        return size() == 0u;
    }

    template<typename T>
    inline bool Queue_endless<T>::push( const T& item )
    {
        Node_t* node = make_node( item );
        publish( node, node, 1u );

        return true;
    }

    template<typename T>
    inline size_t Queue_endless<T>::push( Buffer_view<T> data )
    {
        Node_t* first = nullptr;
        Node_t* last = nullptr;
        for( const T& item: data )
        {
            Node_t* node = make_node( item );

            if( last != nullptr )
            {
                last->next = node;
            }
            else
            {
                first = node;
            }
            last = node;
        }
        if( first != nullptr )
        {
            publish( first, last, data.size() );
        }

        return data.size();
    }

    template<typename T>
    inline bool Queue_endless<T>::pop( T& out_item )
    {
        bool became_empty = false;
        Node_t* node = detach( became_empty );
        const bool popped = ( node != nullptr );

        if( popped )
        {
            out_item = node->value;
            destroy( node );

            if( became_empty )
            {
                m_queue_empty_signal.emit();
            }
        }

        return popped;
    }

    template<typename T>
    inline size_t Queue_endless<T>::pop( Buffer<T>& out_buffer )
    {
        size_t count = 0u;
        bool has_item = true;

        while( ( out_buffer.space() > 0u ) && has_item )
        {
            bool became_empty = false;
            Node_t* node = detach( became_empty );

            has_item = ( node != nullptr );

            if( has_item )
            {
                out_buffer.insert( node->value );
                destroy( node );
                ++count;

                if( became_empty )
                {
                    m_queue_empty_signal.emit();
                }
            }
        }

        return count;
    }

    template<typename T>
    inline Signal& Queue_endless<T>::queue_empty_signal( void )
    {
        return m_queue_empty_signal;
    }

    template<typename T>
    inline Signal& Queue_endless<T>::items_available_signal( void )
    {
        return m_items_available_signal;
    }

    template<typename T>
    inline typename Queue_endless<T>::Node_t* Queue_endless<T>::make_node( const T& item )
    {
        void* storage = m_heap.allocate( sizeof( Node_t ) );
        ASSERT( storage != nullptr );

        return new( storage ) Node_t { nullptr, item };
    }

    template<typename T>
    inline void Queue_endless<T>::destroy( Node_t* node )
    {
        node->~Node_t();
        m_heap.deallocate( node );
    }

    template<typename T>
    inline void Queue_endless<T>::publish( Node_t* first,
                                                Node_t* last,
                                                size_t count )
    {
        bool was_empty;
        {
            Critical_section_guard guard;
            Node_t* const tail = m_tail;

            was_empty = ( tail == nullptr );
            if( was_empty )
            {
                m_head = first;
            }
            else
            {
                tail->next = first;
            }
            m_tail = last;
            m_size += count;
            m_profile.record_peak( m_size );
        }
        if( was_empty )
        {
            m_items_available_signal.emit();
        }
    }

    template<typename T>
    inline typename Queue_endless<T>::Node_t* Queue_endless<T>::detach( bool& became_empty )
    {
        Critical_section_guard guard;
        Node_t* node = m_head;

        if( node != nullptr )
        {
            m_head = node->next;
            --m_size;
            became_empty = ( m_head == nullptr );

            if( became_empty )
            {
                m_tail = nullptr;
            }
        }

        return node;
    }
} // namespace SOMA

#endif // SOMA_QUEUE_ENDLESS_H_
