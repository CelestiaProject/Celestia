// gui.cpp
//
// Copyright (C) 2025-present, the Celestia Development Team
//
// Based on the Qt interface
// Copyright (C) 2005-2008, the Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "gui.h"

#include <algorithm>

#include <celengine/glsupport.h>

#include <imgui_impl_opengl3.h>
#ifdef USE_SDL3
#include <imgui_impl_sdl3.h>
#else
#include <imgui_impl_sdl2.h>
#endif

#include <celengine/simulation.h>
#include <celestia/celestiacore.h>
#include <celutil/stringutils.h>
#include "aboutdialog.h"
#include "clipboard.h"
#include "environment.h"
#include "objectsdialog.h"
#include "renderdialog.h"
#include "timedialog.h"

#include <celutil/fsutils.h>

namespace celestia::sdl
{

Gui::Gui(Private, ImGuiContext* ctx, ImGuiIO* io, CelestiaCore* appCore, std::string&& iniFilename) :
    m_appCore(appCore),
    m_ctx(ctx),
    m_io(io),
    m_iniFilename(std::move(iniFilename))
{
    std::sort(m_scripts.begin(), m_scripts.end(),
              [](const auto& a, const auto& b)
              {
                  return compareIgnoringCase(a.title, b.title) < 0;
              });
}

Gui::~Gui()
{
    if (!m_iniFilename.empty())
        ImGui::SaveIniSettingsToDisk(m_iniFilename.c_str());

    ImGui_ImplOpenGL3_Shutdown();
#ifdef USE_SDL3
    ImGui_ImplSDL3_Shutdown();
#else
    ImGui_ImplSDL2_Shutdown();
#endif
    ImGui::DestroyContext(m_ctx);
}

std::unique_ptr<Gui>
Gui::create(SDL_Window* window, SDL_GLContext context, CelestiaCore* appCore, const Environment& environment)
{
    if (!IMGUI_CHECKVERSION())
        return nullptr;

    ImGuiContext* ctx = ImGui::CreateContext();
    if (ctx == nullptr)
        return nullptr;

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;

    std::filesystem::path iniPath = environment.getImguiSettingsPath();
    std::string iniFilename = util::PathToString(iniPath);

    if (!iniFilename.empty())
        ImGui::LoadIniSettingsFromDisk(iniFilename.c_str());

    ImGui::StyleColorsDark();

#ifdef USE_SDL3
    if (!ImGui_ImplSDL3_InitForOpenGL(window, context))
#else
    if (!ImGui_ImplSDL2_InitForOpenGL(window, context))
#endif
    {
        ImGui::DestroyContext(ctx);
        return nullptr;
    }

    if (!ImGui_ImplOpenGL3_Init())
    {
#ifdef USE_SDL3
        ImGui_ImplSDL3_Shutdown();
#else
        ImGui_ImplSDL2_Shutdown();
#endif
        ImGui::DestroyContext(ctx);
        return nullptr;
    }

    return std::make_unique<Gui>(Private{}, ctx, &io, appCore, std::move(iniFilename));
}

void
Gui::processEvent(const SDL_Event& event) const
{
#ifdef USE_SDL3
    ImGui_ImplSDL3_ProcessEvent(&event);
#else
    ImGui_ImplSDL2_ProcessEvent(&event);
#endif
}

void
Gui::render([[maybe_unused]] Environment& environment)
{
    ImGui_ImplOpenGL3_NewFrame();
#ifdef USE_SDL3
    ImGui_ImplSDL3_NewFrame();
#else
    ImGui_ImplSDL2_NewFrame();
#endif
    ImGui::NewFrame();

    menuBar();

    objectsDialog(m_appCore, &m_isObjectsDialogOpen);
    renderDialog(m_appCore, &m_isRenderDialogOpen);
#ifndef __EMSCRIPTEN__
    if (m_isInputDialogOpen)
    {
        if (ImGui::Begin("Input", &m_isInputDialogOpen, ImGuiWindowFlags_AlwaysAutoResize))
        {
            bool warpCursor = environment.warpCursorRequested();
            if (ImGui::Checkbox("Warp cursor during drags", &warpCursor))
                environment.setWarpCursor(warpCursor);
        }
        ImGui::End();
    }
#endif
    if (m_isAboutDialogOpen)
    {
        if (m_aboutDialog == nullptr)
            m_aboutDialog = std::make_unique<AboutDialog>();
        m_aboutDialog->show(&m_isAboutDialogOpen);
    }

    if (m_isTimeDialogOpen)
    {
        if (m_timeDialog == nullptr)
            m_timeDialog = std::make_unique<TimeDialog>(m_appCore);
        m_timeDialog->show(&m_isTimeDialogOpen);
    }

    ImGui::Render();
    glViewport(0, 0, static_cast<GLsizei>(m_io->DisplaySize.x), static_cast<GLsizei>(m_io->DisplaySize.y));
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void
Gui::menuBar()
{
    ImGui::BeginMainMenuBar();

    if (float menuBarHeight = ImGui::GetFrameHeight() * m_scale; menuBarHeight != m_menuBarHeight)
    {
        m_appCore->setSafeAreaInsets(0, static_cast<int>(menuBarHeight), 0, 0);
        m_menuBarHeight = menuBarHeight;
    }

    if (ImGui::BeginMenu("File"))
    {
        fileMenu();
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Navigation"))
    {
        if (ImGui::MenuItem("Set time...") && !m_isTimeDialogOpen)
        {
            const Observer* observer = m_appCore->getSimulation()->getActiveObserver();
            if (m_timeDialog == nullptr)
                m_timeDialog = std::make_unique<TimeDialog>(m_appCore);
            m_timeDialog->setTime(observer->getTime());
            m_isTimeDialogOpen = true;
        }

        ImGui::Separator();

        if (ImGui::MenuItem("Copy URL##copyCommand", "CTRL+C"))
            doCopy(*m_appCore);
        if (ImGui::MenuItem("Paste URL##pasteCommand", "CTRL+V"))
            doPaste(*m_appCore);
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Help"))
    {
        if (ImGui::MenuItem("About Celestia..."))
            m_isAboutDialogOpen = true;
        ImGui::EndMenu();
    }

    ImGui::EndMainMenuBar();
}

void
Gui::fileMenu()
{
    if (ImGui::BeginMenu("Scripts..."))
    {
        scriptMenu();
        ImGui::EndMenu();
    }

    ImGui::Separator();

    if (ImGui::MenuItem("Objects..."))
        m_isObjectsDialogOpen = true;
    if (ImGui::MenuItem("Render..."))
        m_isRenderDialogOpen = true;
#ifndef __EMSCRIPTEN__
    if (ImGui::MenuItem("Input..."))
        m_isInputDialogOpen = true;
#endif

    ImGui::Separator();
    if (ImGui::MenuItem("Exit"))
        m_isQuitRequested = true;
}

void
Gui::scriptMenu()
{
    for (const auto& item : m_scripts)
    {
        if (ImGui::MenuItem(item.title.c_str()))
            m_appCore->runScript(item.filename);
    }
}

void
Gui::updateScreenDpi(float scale)
{
    if (scale == m_scale)
        return;

    ImGuiIO& io = ImGui::GetIO();

    ImFontConfig fontConfig;
    fontConfig.SizePixels = 13.0f * scale;
    io.Fonts->Clear();
    io.Fonts->AddFontDefault(&fontConfig);
    io.Fonts->Build();
    io.FontGlobalScale = 1.0f / scale;
    io.DisplayFramebufferScale = ImVec2(scale, scale);

    ImGui_ImplOpenGL3_DestroyFontsTexture();
    ImGui_ImplOpenGL3_CreateFontsTexture();

    m_scale = scale;
}

} // end namespace celestia::sdl
