// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef APPLICATION_BLINKY_H_
#define APPLICATION_BLINKY_H_

#include "src/applications/application_common.h"
#include "src/active_components/led.h"

class Application_blinky: public Application_common
{
public:
    explicit Application_blinky( SOMA::Log& log )
        : Application_common( "Blinky", log )
    {
        // intentionally empty
    }

private:
    LED m_red_LED { m_application_task, gpio_led_red, 0.5f, 25u };
};

#endif // APPLICATION_BLINKY_H_
