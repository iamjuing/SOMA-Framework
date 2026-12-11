// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef PLATFORM_WINDOWS_HOST_H_
#define PLATFORM_WINDOWS_HOST_H_

// Call once before starting FreeRTOS to configure the native console.
bool initialize_windows_host( void );
void restore_windows_console_input( void );

#endif // PLATFORM_WINDOWS_HOST_H_
