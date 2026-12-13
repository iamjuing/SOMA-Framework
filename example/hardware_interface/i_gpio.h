// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef HARDWARE_INTERFACE_I_GPIO_H_
#define HARDWARE_INTERFACE_I_GPIO_H_

class I_GPIO
{
public:
    virtual ~I_GPIO( void ) = default;
    virtual void set( bool is_on ) = 0;
};

#endif // HARDWARE_INTERFACE_I_GPIO_H_
