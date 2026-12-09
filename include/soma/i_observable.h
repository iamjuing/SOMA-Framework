// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef SOMA_I_OBSERVABLE_H_
#define SOMA_I_OBSERVABLE_H_

#include "soma/observer.h"

namespace SOMA
{
    class I_observable
    {
    public:
        void subscribe( Observer& observer ) const;
        void unsubscribe( Observer& observer ) const;

    protected:
        void notify( void );

    private:
        mutable Linked_list<Observer> m_observer_list;
        size_t m_active_notifications = 0u;

        void update_subscription( Observer& observer,
                                  bool attach ) const;
    };
} // namespace SOMA

#endif // I_OBSERVABLE_H_
