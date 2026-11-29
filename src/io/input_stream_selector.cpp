// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "soma/io/input_stream_selector.h"

namespace SOMA
{
    Input_stream_selector::Source::Source( I_input_stream& stream )
        : m_stream( stream )
    {
        // intentionally empty
    }

    Input_stream_selector::Source::~Source( void )
    {
        ASSERT( mp_owner == nullptr );
    }

    Input_stream_selector::Input_stream_selector( String_view name,
                                                  Array<Source> sources )
        : I_input_stream( name ),
          m_sources( sources )
    {
        for( size_t index = 0u; index < m_sources.size(); ++index )
        {
            Source& source = m_sources[index];

            ASSERT( source.mp_owner == nullptr );
            source.mp_owner = this;
            source.m_index = index;
            source.m_stream.subscribe( source );
        }
    }

    Input_stream_selector::~Input_stream_selector( void )
    {
        ASSERT( m_pending_source.load() == mc_no_pending_read );

        for( Source& source: m_sources )
        {
            source.m_stream.unsubscribe( source );
            source.mp_owner = nullptr;
        }
    }

    void Input_stream_selector::select( size_t index )
    {
        ASSERT( index < m_sources.size() );

        switch_to( index );
    }

    void Input_stream_selector::deselect( void )
    {
        switch_to( mc_no_selection );
    }

    void Input_stream_selector::switch_to( size_t index )
    {
        if( index != m_selected )
        {
            m_selected = index;

            request_pending_read_cancellation();
        }
    }

    std::optional<size_t> Input_stream_selector::selected( void ) const
    {
        const size_t index = m_selected;

        return index == mc_no_selection ? std::nullopt : std::optional<size_t>( index );
    }

    size_t Input_stream_selector::size( void ) const
    {
        return m_sources.size();
    }

    I_input_stream::Result_e Input_stream_selector::read( Buffer<uint8_t>& buffer )
    {
        const size_t index = m_selected;
        ASSERT( m_pending_source.load() == mc_no_pending_read );

        Result_e result = Result_e::wait;

        m_pending_source = index;
        if( index != mc_no_selection )
        {
            result = m_sources[index].m_stream.read( buffer );

            if( result == Result_e::ready )
            {
                size_t expected = index;

                (void)m_pending_source.compare_exchange_strong( expected, mc_no_pending_read );
            }
        }

        return result;
    }

    void Input_stream_selector::request_read_cancellation( void )
    {
        request_pending_read_cancellation();
    }

    void Input_stream_selector::request_pending_read_cancellation( void )
    {
        const size_t index = m_pending_source.load();
        if( index < m_sources.size() )
        {
            m_sources[index].m_stream.request_read_cancellation();
        }
        else if( index == mc_no_selection )
        {
            size_t expected = mc_no_selection;

            if( m_pending_source.compare_exchange_strong( expected, mc_no_pending_read ) )
            {
                notify();
            }
        }
    }

    void Input_stream_selector::Source::notify_handler( void )
    {
        mp_owner->on_source_ready( m_index );
    }

    void Input_stream_selector::on_source_ready( size_t index )
    {
        size_t expected = index;
        if( m_pending_source.compare_exchange_strong( expected, mc_no_pending_read ) )
        {
            notify();
        }
    }
} // namespace SOMA
