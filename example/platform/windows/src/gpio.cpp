// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "gpio.h"

#include "soma/diagnostics/log.h"
#include "soma/text/text_output.h"

namespace
{
    SOMA::String_view indentation_for_color( SOMA::String_view color )
    {
        SOMA::String_view indentation;

        if( color == SOMA::Color::blue )
        {
            indentation = "            ";
        }
        else if( color == SOMA::Color::green )
        {
            indentation = "                        ";
        }

        return indentation;
    }
}

GPIO::GPIO( SOMA::String_view color )
    : m_color( color ),
      m_indentation( indentation_for_color( color ) )
{
    // intentionally empty
}

void GPIO::set( bool is_on )
{
    ILOG << m_indentation << m_color << ( is_on ? "LED ON" : "LED OFF" ) << SOMA::Color::standard;
}
