// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef LED_H_
#define LED_H_

#include "soma.h"

#include "hardware_interface/i_gpio.h"

class LED
{
public:
    LED( SOMA::Event_task& task,
         I_GPIO& gpio,
         float frequency_hz,
         uint32_t duty_cycle_percent );

private:
    I_GPIO& m_gpio;
    uint32_t m_on_time_ms;
    uint32_t m_off_time_ms;
    bool m_is_on = false;

    SOMA::Task_timer<LED> m_timer;
    SOMA::Task_startup_event<LED> m_startup;

    void on_startup( void );
    void on_timeout( void );
};

#endif // LED_H_
