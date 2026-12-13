// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#ifndef PLATFORM_WINDOWS_FAST_TIMER_H_
#define PLATFORM_WINDOWS_FAST_TIMER_H_

// Call before SOMA::run() and before reading the configured fast timer.
bool initialize_windows_fast_timer( void );

#endif // PLATFORM_WINDOWS_FAST_TIMER_H_
