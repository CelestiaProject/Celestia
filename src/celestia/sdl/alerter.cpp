// alerter.cpp
//
// Copyright (C) 2020-present, the Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "alerter.h"

#ifdef USE_SDL3
#include <SDL3/SDL_messagebox.h>
#else
#include <SDL_messagebox.h>
#endif

namespace celestia::sdl
{

void
Alerter::fatalError(const std::string& msg)
{
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Fatal Error", msg.c_str(), m_window);
}

}
