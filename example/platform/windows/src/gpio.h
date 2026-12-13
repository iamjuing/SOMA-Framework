// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef PLATFORM_WINDOWS_GPIO_H_
#define PLATFORM_WINDOWS_GPIO_H_

#include "hardware_interface/i_gpio.h"
#include "soma/text/string_view.h"
#include "soma/text/text_output.h"

class GPIO final: public I_GPIO
{
public:
    // The color view must remain valid for this object's lifetime.
    explicit GPIO( SOMA::String_view color );

    void set( bool is_on ) override;

private:
    const SOMA::String_view m_color;
    const SOMA::String_view m_indentation;
};

#endif // PLATFORM_WINDOWS_GPIO_H_
