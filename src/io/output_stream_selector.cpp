// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "soma/io/output_stream_selector.h"

namespace SOMA
{
    Output_stream_selector::Source::Source( I_output_stream& stream )
        : m_stream( stream )
    {
        // intentionally empty
    }

    Output_stream_selector::Source::~Source( void )
    {
        ASSERT( mp_owner == nullptr );
    }

    Output_stream_selector::Output_stream_selector( String_view name,
                                                    Array<Source> sources )
        : I_output_stream( name ),
          m_sources( sources )
    {
        for( size_t index = 0u; index < m_sources.size(); ++index )
        {
            Source& source = m_sources[index];

            ASSERT( source.mp_owner == nullptr );
            ASSERT( source.m_index == mc_no_selection );

            source.mp_owner = this;
            source.m_index = index;

            source.m_stream.subscribe( source );
        }
    }

    Output_stream_selector::~Output_stream_selector( void )
    {
        ASSERT( is_write_pending() == false );
        for( Source& source: m_sources )
        {
            source.m_stream.unsubscribe( source );
            source.mp_owner = nullptr;
        }
    }

    bool Output_stream_selector::select( size_t index )
    {
        ASSERT( index < m_sources.size() );

        return switch_to( index );
    }

    bool Output_stream_selector::deselect( void )
    {
        return switch_to( mc_no_selection );
    }

    bool Output_stream_selector::switch_to( size_t index )
    {
        bool rv_success = index == m_selected.load();

        if( ( rv_success == false ) &&
            ( is_write_pending() == false ) )
        {
            m_selected = index;

            rv_success = true;
        }

        return rv_success;
    }

    std::optional<size_t> Output_stream_selector::selected( void ) const
    {
        const size_t index = m_selected.load();

        return index == mc_no_selection ? std::nullopt : std::optional<size_t>( index );
    }

    size_t Output_stream_selector::size( void ) const
    {
        return m_sources.size();
    }

    bool Output_stream_selector::is_write_pending( void ) const
    {
        return m_writing.load() || ( m_pending_source.load() != mc_no_selection );
    }

    I_output_stream::Result_e Output_stream_selector::write( Buffer_view<uint8_t> data )
    {
        ASSERT( is_write_pending() == false );

        const size_t index = m_selected.load();
        Result_e rv_result = Result_e::unavailable;

        if( index != mc_no_selection )
        {
            m_writing = true;
            m_pending_source = index;

            rv_result = m_sources[index].m_stream.write( data );

            if( rv_result != Result_e::wait )
            {
                size_t expected = index;

                (void)m_pending_source.compare_exchange_strong( expected, mc_no_selection );
            }

            m_writing = false;
        }

        return rv_result;
    }

    void Output_stream_selector::Source::notify_handler( void )
    {
        mp_owner->on_source_ready( m_index );
    }

    void Output_stream_selector::on_source_ready( size_t index )
    {
        size_t expected = index;

        if( m_pending_source.compare_exchange_strong( expected, mc_no_selection ) )
        {
            notify();
        }
    }
} // namespace SOMA
