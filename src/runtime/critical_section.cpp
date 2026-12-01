// Copyright (c) 2026 Juraj Buno
// SPDX-License-Identifier: MIT

#include "soma/runtime/critical_section.h"

namespace SOMA
{
    void Critical_section_guard::release()
    {
        if( m_active )
        {
            leave();
            m_active = false;
        }
    }
}
