// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef SOMA_INPUT_STREAM_SELECTOR_H_
#define SOMA_INPUT_STREAM_SELECTOR_H_

#include <atomic>
#include <limits>
#include <optional>

#include "soma/array.h"
#include "soma/io/i_input_stream.h"

namespace SOMA
{
    /// Routes one of the supplied input streams to one consumer, without allocating.
    /// Source records and streams must outlive the selector. Declare their storage
    /// before the selector. All binding is done in the constructor.
    /// Construct during application initialization and destroy only at shutdown,
    /// after the scheduler and callback-producing interrupts have stopped and any
    /// pending read and callbacks have completed.
    /// Call public methods in the owner's context; stream completion callbacks may
    /// run in the producer's context. Do not reenter public methods from a
    /// synchronous notification; defer such work to the owner's task.
    class Input_stream_selector final: public I_input_stream
    {
    public:

        /// A stable, caller-owned binding, registered once during construction.
        class Source final: private Observer
        {
        public:
            explicit Source( I_input_stream& stream );
            ~Source( void );

            Source( const Source& ) = delete;
            Source( Source&& ) = delete;
            Source& operator=( const Source& ) = delete;
            Source& operator=( Source&& ) = delete;

        private:
            friend class Input_stream_selector;

            Input_stream_selector* mp_owner = nullptr;
            I_input_stream& m_stream;
            size_t m_index = 0u; // valid while bound to an owner

            void notify_handler( void ) override;
        };

        Input_stream_selector( String_view name,
                               Array<Source> sources );
        ~Input_stream_selector( void ) override;

        Input_stream_selector( const Input_stream_selector& ) = delete;
        Input_stream_selector( Input_stream_selector&& ) = delete;
        Input_stream_selector& operator=( const Input_stream_selector& ) = delete;
        Input_stream_selector& operator=( Input_stream_selector&& ) = delete;

        /// Select a valid stream index. Selecting the current stream has no effect.
        /// A pending read is cancelled; its consumer is notified on completion.
        /// Already received bytes remain in the caller's buffer.
        void select( size_t index );
        void deselect( void );

        std::optional<size_t> selected( void ) const;
        size_t size( void ) const;

        Result_e read( Buffer<uint8_t>& buffer ) override;
        void request_read_cancellation( void ) override;

    private:
        static constexpr size_t mc_no_selection = std::numeric_limits<size_t>::max();
        static constexpr size_t mc_no_pending_read = mc_no_selection - 1u;
        Array<Source> m_sources;

        size_t m_selected = mc_no_selection;
        // No read: mc_no_pending_read; unselected read: mc_no_selection;
        // otherwise: index of the source holding the pending read.
        std::atomic_size_t m_pending_source { mc_no_pending_read };

        void request_pending_read_cancellation( void );
        void switch_to( size_t index );

        void on_source_ready( size_t index );
    };
} // namespace SOMA

#endif // SOMA_INPUT_STREAM_SELECTOR_H_
