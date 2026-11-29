// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef SOMA_OUTPUT_STREAM_SELECTOR_H_
#define SOMA_OUTPUT_STREAM_SELECTOR_H_

#include <atomic>
#include <limits>
#include <optional>

#include "soma/array.h"
#include "soma/io/i_output_stream.h"

namespace SOMA
{
    /// Routes one producer to one of the supplied output streams, without allocating.
    /// Source records and streams must outlive the selector. Declare their storage
    /// before the selector. All binding is done in the constructor.
    /// Serialize write/select calls in the owner's context; stream completion
    /// callbacks may run in the producer's context. Do not reenter write() from a
    /// synchronous completion. Drain or abort borrowed output before destruction.
    class Output_stream_selector final: public I_output_stream
    {
    public:

        /// A stable, caller-owned binding, registered once during construction.
        class Source final: private Observer
        {
        public:
            explicit Source( I_output_stream& stream );
            ~Source( void );

            Source( const Source& ) = delete;
            Source( Source&& ) = delete;
            Source& operator=( const Source& ) = delete;
            Source& operator=( Source&& ) = delete;

        private:
            friend class Output_stream_selector;

            Output_stream_selector* mp_owner = nullptr;
            I_output_stream& m_stream;
            size_t m_index = std::numeric_limits<size_t>::max();

            void notify_handler( void ) override;
        };

        Output_stream_selector( String_view name,
                                Array<Source> sources );
        ~Output_stream_selector( void ) override;

        Output_stream_selector( const Output_stream_selector& ) = delete;
        Output_stream_selector( Output_stream_selector&& ) = delete;
        Output_stream_selector& operator=( const Output_stream_selector& ) = delete;
        Output_stream_selector& operator=( Output_stream_selector&& ) = delete;

        /// Returns false if changing selection would interrupt a write. The index
        /// must be valid. Selecting the current stream always succeeds.
        bool select( size_t index );
        bool deselect( void );

        std::optional<size_t> selected( void ) const;
        size_t size( void ) const;
        bool is_write_pending( void ) const;

        Result_e write( Buffer_view<uint8_t> data ) override;

    private:
        static constexpr size_t mc_no_selection = std::numeric_limits<size_t>::max();
        Array<Source> m_sources;

        std::atomic_size_t m_selected { mc_no_selection };
        std::atomic_size_t m_pending_source { mc_no_selection };
        std::atomic_bool m_writing { false };

        bool switch_to( size_t index );

        void on_source_ready( size_t index );
    };
} // namespace SOMA

#endif // SOMA_OUTPUT_STREAM_SELECTOR_H_
