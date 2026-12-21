// appwindow.cpp
//
// Copyright (C) 2020-present, the Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "appwindow.h"

#include <cctype>
#include <string>
#include <utility>

#include <celengine/glsupport.h>

#ifdef USE_SDL3
#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_messagebox.h>
#else
#include <SDL_clipboard.h>
#include <SDL_keyboard.h>
#include <SDL_keycode.h>
#include <SDL_messagebox.h>
#endif

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include <celestia/celestiacore.h>
#include <celutil/gettext.h>
#include <celutil/tzutil.h>
#include "alerter.h"
#include "clipboard.h"
#include "gui.h"
#include "settings.h"

namespace celestia::sdl
{

namespace
{

#ifdef __EMSCRIPTEN__
constexpr bool AlwaysHideDragCursor = true;
#else
constexpr bool AlwaysHideDragCursor = false;
#endif

void
setTimezone(CelestiaCore& appCore)
{
    std::string tzName;
    int dstBias;
    if (GetTZInfo(tzName, dstBias))
    {
        appCore.setTimeZoneName(tzName);
        appCore.setTimeZoneBias(dstBias);
    }
}

int
toCelestiaKey(SDL_Keycode key)
{
    switch (key) //NOSONAR
    {
    case SDLK_DOWN:     return CelestiaCore::Key_Down;
    case SDLK_UP:       return CelestiaCore::Key_Up;
    case SDLK_LEFT:     return CelestiaCore::Key_Left;
    case SDLK_RIGHT:    return CelestiaCore::Key_Right;
    case SDLK_END:      return CelestiaCore::Key_End;
    case SDLK_HOME:     return CelestiaCore::Key_Home;
    case SDLK_PAGEDOWN: return CelestiaCore::Key_PageDown;
    case SDLK_PAGEUP:   return CelestiaCore::Key_PageUp;
    case SDLK_RETURN:
    case SDLK_ESCAPE:
    case SDLK_BACKSPACE:
    case SDLK_DELETE:
    case SDLK_TAB:
    case SDLK_SPACE:
         return key;

    case SDLK_F1:       return CelestiaCore::Key_F1;
    case SDLK_F2:       return CelestiaCore::Key_F2;
    case SDLK_F3:       return CelestiaCore::Key_F3;
    case SDLK_F4:       return CelestiaCore::Key_F4;
    case SDLK_F5:       return CelestiaCore::Key_F5;
    case SDLK_F6:       return CelestiaCore::Key_F6;
    case SDLK_F7:       return CelestiaCore::Key_F7;
    case SDLK_F8:       return CelestiaCore::Key_F8;
    case SDLK_F9:       return CelestiaCore::Key_F9;
    case SDLK_F10:      return CelestiaCore::Key_F10;
    case SDLK_F11:      return CelestiaCore::Key_F11;
    case SDLK_F12:      return CelestiaCore::Key_F12;

    case SDLK_KP_0:     return CelestiaCore::Key_NumPad0;
    case SDLK_KP_1:     return CelestiaCore::Key_NumPad1;
    case SDLK_KP_2:     return CelestiaCore::Key_NumPad2;
    case SDLK_KP_3:     return CelestiaCore::Key_NumPad3;
    case SDLK_KP_4:     return CelestiaCore::Key_NumPad4;
    case SDLK_KP_5:     return CelestiaCore::Key_NumPad5;
    case SDLK_KP_6:     return CelestiaCore::Key_NumPad6;
    case SDLK_KP_7:     return CelestiaCore::Key_NumPad7;
    case SDLK_KP_8:     return CelestiaCore::Key_NumPad8;
    case SDLK_KP_9:     return CelestiaCore::Key_NumPad9;
    case SDLK_KP_DECIMAL:
        return CelestiaCore::Key_NumPadDecimal;

    default:
        return (key >= 32 && key <= 127) ? key : -1;
    }
}

int
toCelestiaButton(int button)
{
    switch (button)
    {
    case SDL_BUTTON_LEFT:
        return CelestiaCore::LeftButton;
    case SDL_BUTTON_MIDDLE:
        return CelestiaCore::MiddleButton;
    case SDL_BUTTON_RIGHT:
        return CelestiaCore::RightButton;
    default:
        return -1;
    }
}

float
getScalingFactor(const CelestiaCore& appCore)
{
    return static_cast<float>(appCore.getScreenDpi()) / 96.0f;
}

#ifdef __EMSCRIPTEN__
void
mainRunLoopHandler(void* arg)
{
    auto app = static_cast<AppWindow*>(arg);
    if (!app->update())
        emscripten_cancel_main_loop();
}
#endif

} // end unnamed namespace

AppWindow::AppWindow(Private,
                     const std::shared_ptr<Environment>& environment,
                     std::unique_ptr<CelestiaCore>&& celestiaCore,
                     std::unique_ptr<Alerter>&& alerter,
                     UniqueWindow&& window,
                     UniqueGLContext&& context,
                     bool isFullscreen) :
    m_environment(environment),
    m_window(std::move(window)),
    m_context(std::move(context)),
    m_appCore(std::move(celestiaCore)),
    m_alerter(std::move(alerter)),
    m_isFullscreen(isFullscreen)
{
    m_alerter->setWindow(m_window.get());
}

AppWindow::~AppWindow() = default;

void
AppWindow::dumpGLInfo() const
{
    const char* s;
    s = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    if (s != nullptr)
        fmt::print("GL Version: {}\n", s);

    s = reinterpret_cast<const char*>(glGetString(GL_VENDOR));
    if (s != nullptr)
        fmt::print("GL Vendor: {}\n", s);

    s = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    if (s != nullptr)
        fmt::print("GL Renderer: {}\n", s);

    s = reinterpret_cast<const char*>(glGetString(GL_SHADING_LANGUAGE_VERSION));
    if (s != nullptr)
        fmt::print("GLSL Version: {}\n", s);
}

bool
AppWindow::run(const Settings& settings)
{
    if (!m_appCore->initRenderer(settings.textureResolution, std::nullopt, settings.sceneMSAASamples))
        return false;

    auto renderer = m_appCore->getRenderer();
    const auto* config = m_appCore->getConfig();

    renderer->setShadowMapSize(config->renderDetails.ShadowMapSize);
    renderer->setSolarSystemMaxDistance(config->renderDetails.SolarSystemMaxDistance);
    renderer->setStarPointRadius(config->renderDetails.stars.pointRadius);
    renderer->setStarOptimization(config->renderDetails.stars.optimization);
    renderer->setStarMaxIrradiance(config->renderDetails.stars.maxIrradiance);
    renderer->setStarExposure(config->renderDetails.stars.exposure);
    renderer->setToneMappingExposure(config->renderDetails.output.toneMappingExposure);

    settings.apply(m_appCore.get());

    m_appCore->start();
    setTimezone(*m_appCore);
#ifdef USE_SDL3
    SDL_GetWindowSizeInPixels(m_window.get(), &m_width, &m_height);
#else
    SDL_GL_GetDrawableSize(m_window.get(), &m_width, &m_height);
#endif
    m_appCore->resize(m_width, m_height);

#ifdef USE_SDL3
    SDL_StartTextInput(m_window.get());
#else
    SDL_StartTextInput();
#endif

    m_gui = Gui::create(m_window.get(), m_context.get(), m_appCore.get(), *m_environment);
    if (m_gui == nullptr)
        return false;

    updateScreenDpi();

#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop_arg(&mainRunLoopHandler, this, 0, 1);
#else
    while (update())
    {
        // loop until done
    }
#endif

    auto saveSettings = Settings::fromApplication(*this, m_appCore.get());
    saveSettings.warpCursor = m_environment->warpCursorRequested();
    saveSettings.save(m_environment->getSettingsPath());

#ifdef USE_SDL3
    SDL_StopTextInput(m_window.get());
#else
    SDL_StopTextInput();
#endif

    return true;
}

bool
AppWindow::update()
{
    for (;;)
    {
        SDL_Event event;
#if USE_SDL3
        if (!SDL_PollEvent(&event))
#else
        if (SDL_PollEvent(&event) == 0)
#endif
            break;

        m_gui->processEvent(event);
        switch (event.type)
        {
#ifdef USE_SDL3
#define COMPAT_EVENT_NAME(name2, name3) SDL_EVENT_ ## name3
#else
#define COMPAT_EVENT_NAME(name2, name3) SDL_ ## name2
#endif

        case COMPAT_EVENT_NAME(QUIT, QUIT):
            return false;
        case COMPAT_EVENT_NAME(TEXTINPUT, TEXT_INPUT):
            handleTextInputEvent(event.text);
            break;
        case COMPAT_EVENT_NAME(KEYDOWN, KEY_DOWN):
            handleKeyDownEvent(event.key);
            break;
        case COMPAT_EVENT_NAME(KEYUP, KEY_UP):
            handleKeyUpEvent(event.key);
            break;
        case COMPAT_EVENT_NAME(MOUSEBUTTONDOWN, MOUSE_BUTTON_DOWN):
            handleMouseButtonDownEvent(event.button);
            break;
        case COMPAT_EVENT_NAME(MOUSEBUTTONUP, MOUSE_BUTTON_UP):
            handleMouseButtonUpEvent(event.button);
            break;
        case COMPAT_EVENT_NAME(MOUSEWHEEL, MOUSE_WHEEL):
            handleMouseWheelEvent(event.wheel);
            break;
        case COMPAT_EVENT_NAME(MOUSEMOTION, MOUSE_MOTION):
            handleMouseMotionEvent(event.motion);
            break;
#undef COMPAT_EVENT_NAME
#ifdef USE_SDL3
        default:
            if (event.type >= SDL_EVENT_WINDOW_FIRST && event.type <= SDL_EVENT_WINDOW_LAST)
                handleWindowEvent(event.window);
#else
        case SDL_WINDOWEVENT:
            handleWindowEvent(event.window);
            break;
        default:
            break;
#endif
        }
    }

    m_appCore->tick();
    m_appCore->draw();
    m_gui->render(*m_environment);
    SDL_GL_SwapWindow(m_window.get());

    return !m_gui->isQuitRequested();
}

void
AppWindow::handleTextInputEvent(const SDL_TextInputEvent& event)
{
    if (m_gui->wantCaptureKeyboard())
        return;

    m_appCore->charEntered(event.text, 0);
}

void
AppWindow::handleKeyDownEvent(const SDL_KeyboardEvent& event)
{
    if (m_gui->wantCaptureKeyboard())
        return;

#ifdef USE_SDL3
    const auto sdlKey = event.key;
#else
    const auto sdlKey = event.keysym.sym;
#endif

    switch (sdlKey)
    {
    case SDLK_TAB:
    case SDLK_BACKSPACE:
    case SDLK_DELETE:
    case SDLK_ESCAPE:
        m_appCore->charEntered(static_cast<char>(sdlKey), 0);
        [[fallthrough]];
    case SDLK_RETURN:
        return;
    default:
        break;
    }

    int key = toCelestiaKey(sdlKey);
    if (key == -1)
        return;

    int mod = 0;
#if USE_SDL3
    if ((event.mod & SDL_KMOD_CTRL) != 0)
#else
    if ((event.keysym.mod & KMOD_CTRL) != 0)
#endif
    {
        mod |= CelestiaCore::ControlKey;

        if (int k = std::tolower(static_cast<unsigned char>(key)); k >= 'a' && k <= 'z')
        {
            switch (k)
            {
            case 'c':
                doCopy(*m_appCore);
                break;
            case 'v':
                doPaste(*m_appCore);
                break;
            default:
                key = k + 1 - 'a';
                m_appCore->charEntered(static_cast<char>(key), mod);
            }
            return;
        }
    }

#if USE_SDL3
    if ((event.mod & SDL_KMOD_SHIFT) != 0)
#else
    if ((event.keysym.mod & KMOD_SHIFT) != 0)
#endif
        mod |= CelestiaCore::ShiftKey;

    m_appCore->keyDown(key, mod);
}

void
AppWindow::handleKeyUpEvent(const SDL_KeyboardEvent& event)
{
    if (m_gui->wantCaptureKeyboard())
        return;

#ifdef USE_SDL3
    const auto sdlKey = event.key;
#else
    const auto sdlKey = event.keysym.sym;
#endif

    if (sdlKey == SDLK_RETURN)
    {
#ifdef USE_SDL3
        if ((event.mod & SDL_KMOD_ALT) != 0)
#else
        if ((event.keysym.mod & KMOD_ALT) != 0)
#endif
            toggleFullscreen();
        else
            m_appCore->charEntered(SDLK_RETURN, 0);
        return;
    }

    int key = toCelestiaKey(sdlKey);
    if (key == -1)
        return;

    int mod = 0;
#ifdef USE_SDL3
    if ((event.mod & SDL_KMOD_CTRL) != 0)
#else
    if ((event.keysym.mod & KMOD_CTRL) != 0)
#endif
    {
        mod |= CelestiaCore::ControlKey;
        if (key >= '0' && key <= '9')
        {
            m_appCore->charEntered(static_cast<char>(key), mod);
            return;
        }
    }

#ifdef USE_SDL3
    if ((event.mod & SDL_KMOD_SHIFT) != 0)
#else
    if ((event.keysym.mod & KMOD_SHIFT) != 0)
#endif
        mod |= CelestiaCore::ShiftKey;

    m_appCore->keyUp(key, mod);
}

void
AppWindow::handleMouseButtonDownEvent(const SDL_MouseButtonEvent& event)
{
    if (m_gui->wantCaptureMouse())
        return;

    int button = toCelestiaButton(event.button);
    if (button == -1)
        return;

    if ((button & (CelestiaCore::LeftButton | CelestiaCore::RightButton)) != 0)
    {
        if (m_dragButtons == 0)
            m_environment->beginDrag();
        m_dragButtons |= button;
    }
    m_lastX = event.x;
    m_lastY = event.y;
    float scaling = getScalingFactor(*m_appCore);
    m_appCore->mouseButtonDown(static_cast<float>(event.x) * scaling,
                               static_cast<float>(event.y) * scaling,
                               button);
}

void
AppWindow::handleMouseButtonUpEvent(const SDL_MouseButtonEvent& event)
{
    int button = toCelestiaButton(event.button);
    if (button == -1)
        return;

    if ((m_dragButtons & button) != 0)
    {
        m_dragButtons &= ~button;
        if (m_dragButtons == 0)
        {
#if USE_SDL3
            if (!SDL_CursorVisible())
#else
            if (SDL_ShowCursor(SDL_QUERY) == SDL_DISABLE)
#endif
            {
#if USE_SDL3
                SDL_ShowCursor();
#else
                SDL_ShowCursor(SDL_ENABLE);
#endif
                if (m_environment->warpsCursor())
                    SDL_WarpMouseInWindow(m_window.get(), m_lastX, m_lastY);
            }
            m_environment->endDrag();
        }
    }
    else if (m_gui->wantCaptureMouse())
        return;

    float scaling = getScalingFactor(*m_appCore);
    m_appCore->mouseButtonUp(static_cast<float>(event.x) * scaling,
                             static_cast<float>(event.y) * scaling,
                             button);
}

void
AppWindow::handleMouseWheelEvent(const SDL_MouseWheelEvent& event)
{
    if (m_gui->wantCaptureMouse())
        return;

    float scaling = getScalingFactor(*m_appCore);
    if (event.y > 0) // scroll up
        m_appCore->mouseWheel(-scaling, 0);
    else if (event.y < 0) // scroll down
        m_appCore->mouseWheel(scaling, 0);
}

void
AppWindow::handleMouseMotionEvent(const SDL_MouseMotionEvent& event)
{
    if (m_gui->wantCaptureMouse())
        return;

    int buttons = 0;
    if ((event.state & SDL_BUTTON_LMASK) != 0)
        buttons |= CelestiaCore::LeftButton;
    if ((event.state & SDL_BUTTON_RMASK) != 0)
        buttons |= CelestiaCore::RightButton;

    buttons &= m_dragButtons;
    if (buttons == 0)
        return;

    const bool warp = m_environment->warpsCursor();
    Sint32 dx = event.x - m_lastX;
    Sint32 dy = event.y - m_lastY;
    if ((AlwaysHideDragCursor || warp) &&
#ifdef USE_SDL3
        SDL_CursorVisible())
#else
        SDL_ShowCursor(SDL_QUERY) == SDL_ENABLE)
#endif
    {
#ifdef USE_SDL3
        SDL_HideCursor();
#else
        SDL_ShowCursor(SDL_DISABLE);
#endif
        m_lastX = event.x;
        m_lastY = event.y;
    }

    float scaling = getScalingFactor(*m_appCore);
    m_appCore->mouseMove(static_cast<float>(dx) * scaling,
                         static_cast<float>(dy) * scaling,
                         buttons);
    if (warp)
        SDL_WarpMouseInWindow(m_window.get(), m_lastX, m_lastY);
    else
    {
        m_lastX = event.x;
        m_lastY = event.y;
    }
}

void
AppWindow::handleWindowEvent(const SDL_WindowEvent& event)
{
#ifdef USE_SDL3
    if (event.type == SDL_EVENT_WINDOW_RESIZED)
#else
    if (event.event == SDL_WINDOWEVENT_RESIZED)
#endif
    {
#ifdef USE_SDL3
        SDL_GetWindowSizeInPixels(m_window.get(), &m_width, &m_height);
#else
        SDL_GL_GetDrawableSize(m_window.get(), &m_width, &m_height);
#endif
        m_appCore->resize(m_width, m_height);
        updateScreenDpi();
    }
#ifdef USE_SDL3
    else if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST &&
#else
    else if (event.event == SDL_WINDOWEVENT_FOCUS_LOST &&
#endif
             m_dragButtons != 0)
    {
#ifdef USE_SDL3
        SDL_ShowCursor();
#else
        SDL_ShowCursor(SDL_ENABLE);
#endif
        m_dragButtons = 0;
        m_environment->endDrag();
    }
}

void
AppWindow::toggleFullscreen()
{
    if (m_isFullscreen)
    {
#if USE_SDL3
        if (SDL_SetWindowFullscreen(m_window.get(), false))
#else
        if (SDL_SetWindowFullscreen(m_window.get(), 0) == 0)
#endif
            m_isFullscreen = false;
        else
            return;
    }
#if USE_SDL3
    else if (SDL_SetWindowFullscreen(m_window.get(), true))
#else
    else if (SDL_SetWindowFullscreen(m_window.get(), SDL_WINDOW_FULLSCREEN_DESKTOP) == 0)
#endif
    {
        m_isFullscreen = true;
    }
    else
    {
        return;
    }

    int width;
    int height;
#ifdef USE_SDL3
    SDL_GetWindowSizeInPixels(m_window.get(), &width, &height);
#else
    SDL_GL_GetDrawableSize(m_window.get(), &width, &height);
#endif
    m_appCore->resize(width, height);
    updateScreenDpi();
}

void
AppWindow::updateScreenDpi()
{
    int windowWidth{ 0 };
    int windowHeight{ 0 };
    SDL_GetWindowSize(m_window.get(), &windowWidth, &windowHeight);
    if (windowHeight == 0)
        return;

    float scale = static_cast<float>(m_height) / static_cast<float>(windowHeight);
    if (scale == m_scale)
        return;

    m_scale = scale;
    m_appCore->setScreenDpi(static_cast<int>(96.0f * scale));
    m_gui->updateScreenDpi(scale);
}

void
AppWindow::getSize(int& width, int& height) const
{
    SDL_GetWindowSize(m_window.get(), &width, &height);
}

void
AppWindow::getPosition(int& x, int& y) const
{
    SDL_GetWindowPosition(m_window.get(), &x, &y);
}

} // end namespace celestia::sdl
