// environment.cpp
//
// Copyright (C) 2020-present, the Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "environment.h"

#include <cstdio>
#include <fstream>
#include <string_view>
#include <system_error>
#include <utility>

#ifdef USE_SDL3
#include <SDL3/SDL.h>
#else
#include <SDL.h>
#endif

#include <celestia/celestiacore.h>
#include <celutil/fsutils.h>
#include "alerter.h"
#include "appwindow.h"
#include "gui.h"
#include "helpers.h"
#include "settings.h"

using namespace std::string_view_literals;

namespace celestia::sdl
{

namespace
{

UniqueSDL<char>
getPrefsDirectory()
{
    return UniqueSDL<char>{ SDL_GetPrefPath("Celestia Project", "Celestia") };
}

} // end unnamed namespace

Environment::~Environment()
{
    SDL_Quit();
}

std::shared_ptr<Environment>
Environment::init()
{
    static std::weak_ptr<Environment> g_environment;
    if (auto environment = g_environment.lock(); environment != nullptr)
        return environment;

#ifdef USE_SDL3
    if (!SDL_Init(SDL_INIT_VIDEO))
#else
    if (SDL_Init(SDL_INIT_VIDEO) != 0)
#endif
    {
        fatalError("Failed to initialize SDL: {}", SDL_GetError());
        return nullptr;
    }

    auto environment = std::make_shared<Environment>(Private{});
    g_environment = environment;
    return environment;
}

bool
Environment::setGLAttributes(int aaSamples) const
{
#ifdef USE_SDL3
    if (!SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1))
#else
    if (SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1) != 0)
#endif
    {
        fatalError("Failed to set double buffering: {}", SDL_GetError());
        return false;
    }

#ifdef USE_SDL3
    if (!SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24))
#else
    if (SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24) != 0)
#endif
    {
        fatalError("Failed to set depth size: {}", SDL_GetError());
        return false;
    }

#ifdef GL_ES
#ifdef USE_SDL3
    if (!SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES))
#else
    if (SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES) != 0)
#endif
    {
        fatalError("Failed to set OpenGL context: {}", SDL_GetError());
        return false;
    }

#ifdef USE_SDL3
    if (!SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3) ||
        !SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0))
#else
    if (SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3) != 0 ||
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0) != 0)
#endif
    {
        fatalError("Failed to set context version: {}", SDL_GetError());
        return false;
    }
#else
#ifdef USE_SDL3
    if (!SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE))
#else
    if (SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE) != 0)
#endif
    {
        fatalError("Failed to set OpenGL context: {}", SDL_GetError());
        return false;
    }

#ifdef USE_SDL3
    if (!SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3) ||
        !SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3))
#else
    if (SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3) != 0 ||
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3) != 0)
#endif
    {
        fatalError("Failed to set context version: {}", SDL_GetError());
        return false;
    }
#endif

    if (aaSamples > 1 &&
#ifdef USE_SDL3
        (!SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1) ||
         !SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, aaSamples)))
#else
        (SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1) != 0 ||
         SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, aaSamples) != 0))
#endif
    {
        fmt::print("Could not set multisample anti-aliasing\n");
    }

    return true;
}

std::unique_ptr<AppWindow>
Environment::createAppWindow(const Settings& settings,
                             std::unique_ptr<CelestiaCore>&& celestiaCore,
                             std::unique_ptr<Alerter>&& alerter)
{
#ifdef USE_SDL3
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetStringProperty(props, SDL_PROP_WINDOW_CREATE_TITLE_STRING, "Celestia");
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_X_NUMBER, settings.positionX);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_Y_NUMBER, settings.positionY);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, settings.width);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, settings.height);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_OPENGL_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_RESIZABLE_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_HIGH_PIXEL_DENSITY_BOOLEAN, true);
    if (settings.isFullscreen)
        SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_FULLSCREEN_BOOLEAN, true);

    UniqueWindow window{ SDL_CreateWindowWithProperties(props) };
    SDL_DestroyProperties(props);
#else
    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
    if (settings.isFullscreen)
        flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;

    UniqueWindow window{ SDL_CreateWindow("Celestia",
                                          settings.positionX, settings.positionY,
                                          settings.width, settings.height,
                                          flags) };
#endif
    if (!window)
    {
        fatalError("Could not create Window: {}", SDL_GetError());
        return nullptr;
    }
    UniqueGLContext context{ SDL_GL_CreateContext(window.get()) };
    if (context.get() == nullptr)
    {
        fatalError("Could not create OpenGL context: {}", SDL_GetError());
        return nullptr;
    }

    // First try to enable adaptive sync and then vsync
#ifdef USE_SDL3
    if (!SDL_GL_SetSwapInterval(-1))
#else
    if (SDL_GL_SetSwapInterval(-1) == -1)
#endif
        SDL_GL_SetSwapInterval(1);

    gl::init();
#ifdef GL_ES
    if (!gl::checkVersion(gl::GLES_3_0))
    {
        fatalError("Celestia requires OpenGL ES 3.0");
        return nullptr;
    }
#else
    if (!gl::checkVersion(gl::GL_3_3))
    {
        fatalError("Celestia requires OpenGL 3.3");
        return nullptr;
    }
#endif

    return std::make_unique<AppWindow>(AppWindow::Private{},
                                       shared_from_this(),
                                       std::move(celestiaCore),
                                       std::move(alerter),
                                       std::move(window),
                                       std::move(context),
                                       settings.isFullscreen);
}

std::filesystem::path
Environment::getSettingsPath() const
{
    UniqueSDL<char> prefsPath = getPrefsDirectory();
    if (prefsPath == nullptr)
        return {};
    return util::U8Path(prefsPath.get()) / "sdlsettings.dat";
}

std::filesystem::path
Environment::getImguiSettingsPath() const
{
    UniqueSDL<char> prefsPath = getPrefsDirectory();
    if (prefsPath == nullptr)
        return {};
    return util::U8Path(prefsPath.get()) / "imguisettings.ini";
}

} // end namespace celestia::sdl
