// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "soma/i_observable.h"

#include "soma/runtime/critical_section.h"

namespace SOMA
{
    void I_observable::subscribe( Observer& observer ) const
    {
        update_subscription( observer, true );
    }

    void I_observable::unsubscribe( Observer& observer ) const
    {
        update_subscription( observer, false );
    }

    void I_observable::update_subscription( Observer& observer,
                                            bool attach ) const
    {
        ASSERT( Task::in_ISR() == false );

        for( ;; )
        {
            {
                Critical_section_guard guard;

                if( m_active_notifications == 0u )
                {
                    if( attach )
                    {
                        m_observer_list.insert( observer );
                    }
                    else
                    {
                        m_observer_list.remove( observer );
                    }

                    return;
                }
            }

            vTaskDelay( 1 );
        }
    }

    void I_observable::notify( void )
    {
        bool has_observers;
        {
            Critical_section_guard guard;

            has_observers = m_observer_list.size() > 0u;

            if( has_observers )
            {
                ++m_active_notifications;
            }
        }

        if( has_observers )
        {
            for( Observer& observer: m_observer_list )
            {
                observer.notify();
            }

            Critical_section_guard guard;

            --m_active_notifications;
        }
    }
} // namespace SOMA
