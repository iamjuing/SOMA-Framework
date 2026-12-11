// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef APPLICATION_BLINKY_H_
#define APPLICATION_BLINKY_H_

#include "src/active_components/blinky.h"
#include "src/applications/application_common.h"

class Application_blinky: public Application_common
{
public:
    explicit Application_blinky( SOMA::Log& log )
        : Application_common( "Blinky", log )
    {
        // intentionally empty
    }

private:
    Blinky m_blinky { m_application_task, PAL::m_LED };
};

#endif // APPLICATION_BLINKY_H_
