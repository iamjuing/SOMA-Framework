// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include <cstdio>
#include <cstdlib>

#include "platform/windows/fast_timer.h"
#include "platform/windows/windows_host.h"
#include "src/main.h"

int main( void )
{
    int result = EXIT_FAILURE;

    if( initialize_windows_fast_timer() == false )
    {
        std::fputs( "Could not initialize the Windows performance counter.\n", stderr );
    }
    else if( initialize_windows_host() == false )
    {
        std::fputs( "Could not initialize the Windows console.\n", stderr );
    }
    else
    {
        main_cpp();
    }

    return result;
}
