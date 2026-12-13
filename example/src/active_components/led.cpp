// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "src/active_components/led.h"

#include "soma/diagnostics/log.h"

LED::LED( SOMA::Event_task& task,
          I_GPIO& gpio,
          float frequency_hz,
          uint32_t duty_cycle_percent )
    : m_gpio( gpio ),
      m_on_time_ms( 0u ),
      m_off_time_ms( 0u ),
      m_timer( task, *this, &LED::on_timeout ),
      m_startup( task, *this, &LED::on_startup )
{
    ASSERT( frequency_hz > 0.0f && frequency_hz <= 1000.0f );
    ASSERT( duty_cycle_percent <= 100u );

    const double period_ms_exact = 1000.0 / static_cast<double>( frequency_hz );

    ASSERT( period_ms_exact <= SOMA::B_task_timer::max_time_ms() );

    const uint32_t period_ms = static_cast<uint32_t>( period_ms_exact );

    m_on_time_ms = static_cast<uint32_t>( ( static_cast<uint64_t>( period_ms ) * duty_cycle_percent ) / 100u );
    m_off_time_ms = period_ms - m_on_time_ms;

    if( duty_cycle_percent != 0u && duty_cycle_percent != 100u )
    {
        // Each phase must span at least one system tick.
        ASSERT( m_on_time_ms > 0u && m_off_time_ms > 0u );
        ASSERT( static_cast<uint64_t>( m_on_time_ms ) * SOMA_CONFIG_TICK_RATE_HZ >= 1000u );
        ASSERT( static_cast<uint64_t>( m_off_time_ms ) * SOMA_CONFIG_TICK_RATE_HZ >= 1000u );
    }
}

void LED::on_startup( void )
{
    m_is_on = m_on_time_ms != 0u;
    m_gpio.set( m_is_on );
    if( m_on_time_ms != 0u && m_off_time_ms != 0u )
    {
        m_timer.start( m_on_time_ms );
    }
}

void LED::on_timeout( void )
{
    m_is_on = !m_is_on;

    m_gpio.set( m_is_on );
    m_timer.start( m_is_on ? m_on_time_ms : m_off_time_ms );
}
