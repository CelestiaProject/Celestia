// sdlmain.cpp
//
// Copyright (C) 2020-present, the Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include <cerrno>
#include <cstdlib>
#include <system_error>
#include <utility>

#include <celestia/celestiacore.h>
#include <celutil/gettext.h>
#include "alerter.h"
#include "appwindow.h"
#include "environment.h"
#include "settings.h"

#ifdef _WIN32
#include <fmt/format.h>
#include <windows.h>
#endif

namespace
{

std::filesystem::path
getDataDir()
{
#ifdef _WIN32
    fmt::basic_memory_buffer<wchar_t, MAX_PATH + 1> buffer;
    buffer.resize(MAX_PATH + 1);

    std::size_t size;
    errno_t result;
    while ((result = _wgetenv_s(&size, buffer.data(), buffer.size(), L"CELESTIA_DATA_DIR")) == ERANGE)
        buffer.resize(size);
    if (result == 0 && size > 0)
        return buffer.data();
#else
    if (const char* dataDirEnv = std::getenv("CELESTIA_DATA_DIR"); dataDirEnv)
        return dataDirEnv;
#endif

    return CONFIG_DATA_DIR;
}

}

int
main(int argc, char **argv)
{
    using celestia::sdl::Environment;
    using celestia::sdl::Settings;

    CelestiaCore::initLocale();

#ifdef ENABLE_NLS
    bindtextdomain("celestia", LOCALEDIR);
    bind_textdomain_codeset("celestia", "UTF-8");
    bindtextdomain("celestia-data", LOCALEDIR);
    bind_textdomain_codeset("celestia", "UTF-8");
    textdomain("celestia");
#endif

    auto environment = Environment::init();
    if (!environment)
        return EXIT_FAILURE;

    Settings settings = Settings::load(environment->getSettingsPath());
#ifndef __EMSCRIPTEN__
    environment->setWarpCursor(settings.warpCursor);
#endif

    auto celestiaCore = std::make_unique<CelestiaCore>();
    auto alerter = std::make_unique<celestia::sdl::Alerter>();
    celestiaCore->setAlerter(alerter.get());
    celestiaCore->setCursorHandler(environment.get());

    // celestia.cfg and the paths inside it are relative to the data directory,
    // so change to it before initializing the simulation.
    std::filesystem::path dataDir = getDataDir();

    std::error_code ec;
    std::filesystem::current_path(dataDir, ec);
    if (ec)
    {
        alerter->fatalError(_("Celestia is unable to run because the data directory was not "
                              "found, probably due to improper installation."));
        return EXIT_FAILURE;
    }

    if (!celestiaCore->initSimulation())
        return EXIT_FAILURE;

    if (!environment->setGLAttributes(celestiaCore->getConfig()->renderDetails.output.presentAaSamples))
        return EXIT_FAILURE;

    auto window = environment->createAppWindow(settings, std::move(celestiaCore), std::move(alerter));
    if (!window)
        return EXIT_FAILURE;

    window->dumpGLInfo();
    return window->run(settings) ? EXIT_SUCCESS : EXIT_FAILURE;
}
