// gui.h
//
// Copyright (C) 2025-present, the Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#pragma once

#include <memory>
#include <string>
#include <vector>

#include <imgui.h>
#ifdef USE_SDL3
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_video.h>
#else
#include <SDL_events.h>
#include <SDL_video.h>
#endif

#include <celestia/scriptmenu.h>

class CelestiaCore;

namespace celestia::sdl
{

class AboutDialog;
class Environment;
class TimeDialog;

class Gui //NOSONAR
{
    struct Private { explicit Private() = default; };

public:
    Gui(Private, ImGuiContext*, ImGuiIO*, CelestiaCore*, std::string&&);
    ~Gui();

    static std::unique_ptr<Gui> create(SDL_Window*,
                                       SDL_GLContext,
                                       CelestiaCore*,
                                       const Environment&);

    void processEvent(const SDL_Event&) const;
    void render(Environment&);

    inline bool wantCaptureKeyboard() const { return m_io->WantCaptureKeyboard; }
    inline bool wantCaptureMouse() const { return m_io->WantCaptureMouse; }
    inline bool isQuitRequested() const { return m_isQuitRequested; }

    void updateScreenDpi(float scale);

private:
    void menuBar();
    void fileMenu();
    void scriptMenu();

    CelestiaCore* m_appCore;
    ImGuiContext* m_ctx;
    ImGuiIO* m_io;
    std::string m_iniFilename;

    std::vector<ScriptMenuItem> m_scripts{ ScanScriptsDirectory("scripts", false) };

    std::unique_ptr<AboutDialog> m_aboutDialog;
    std::unique_ptr<TimeDialog> m_timeDialog;

    bool m_isAboutDialogOpen{ false };
    bool m_isObjectsDialogOpen{ false };
    bool m_isRenderDialogOpen{ false };
#ifndef __EMSCRIPTEN__
    bool m_isInputDialogOpen{ false };
#endif
    bool m_isTimeDialogOpen{ false };

    float m_menuBarHeight{ 0.0f };
    float m_scale{ 1.0f };

    bool m_isQuitRequested{ false };
};

} // end namespace celestia::sdl
