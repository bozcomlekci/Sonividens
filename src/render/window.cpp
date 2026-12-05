#include "render/window.hpp"
#include "render/gl.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <stdexcept>
#include <iostream>
#include <dwmapi.h>

#pragma comment(lib, "dwmapi.lib")

// For older Windows SDKs where these might not be defined
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif

namespace sonividens::render {

static void update_window_rounding(HWND hwnd, int w, int h, bool borderless) {
    if (borderless) {
        // Aggressive rounding: 60px diameter for the bubble look
        HRGN region = CreateRoundRectRgn(0, 0, w + 1, h + 1, 60, 60);
        SetWindowRgn(hwnd, region, TRUE);
    } else {
        SetWindowRgn(hwnd, NULL, TRUE);
    }
}

static LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    Window::WindowState* state = nullptr;
    
    if (msg == WM_NCCREATE) {
        CREATESTRUCT* cs = (CREATESTRUCT*)lparam;
        state = reinterpret_cast<Window::WindowState*>(cs->lpCreateParams);
        SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)state);
    } else {
        state = reinterpret_cast<Window::WindowState*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
    }

    switch (msg) {
        case WM_CLOSE:
        case WM_DESTROY:
            if (state) state->should_close = true;
            PostQuitMessage(0);
            return 0;
        case WM_KEYDOWN:
            if (state) state->key_queue.push_back(static_cast<int>(wparam));
            return 0;
        case WM_CHAR:
            if (state) state->char_queue.push_back(static_cast<wchar_t>(wparam));
            return 0;
        case WM_SIZE:
            if (state) {
                state->width = LOWORD(lparam);
                state->height = HIWORD(lparam);
                update_window_rounding(hwnd, state->width, state->height, state->is_borderless);
            }
            break;
        case WM_ERASEBKGND:
            return 1;
        case WM_MOUSEMOVE:
            if (state) {
                state->mouse.x = LOWORD(lparam);
                state->mouse.y = HIWORD(lparam);
            }
            break;
        case WM_LBUTTONDOWN:
            if (state) {
                state->mouse.left_down = true;
                state->mouse.was_left_clicked = true;
            }
            break;
        case WM_LBUTTONUP:
            if (state) state->mouse.left_down = false;
            break;
        case WM_RBUTTONDOWN:
            // Right-drag rotates the audio sphere -- capture so we keep getting
            // WM_MOUSEMOVE / WM_RBUTTONUP even when the cursor leaves the
            // window client area mid-drag.
            if (state) {
                state->mouse.right_down = true;
                SetCapture(hwnd);
            }
            break;
        case WM_RBUTTONUP:
            if (state) {
                state->mouse.right_down = false;
                ReleaseCapture();
            }
            break;
        case WM_NCHITTEST: {
            POINT pt = { LOWORD(lparam), HIWORD(lparam) };
            ScreenToClient(hwnd, &pt);
            RECT rect;
            GetClientRect(hwnd, &rect);
            
            int border = 12; // Margin for resize handles
            
            bool left   = pt.x < border;
            bool right  = pt.x > rect.right - border;
            bool top    = pt.y < border;
            bool bottom = pt.y > rect.bottom - border;
            
            if (state && state->is_borderless) {
                // EXEMPTION: top-right zone is the exit button -- HTCLIENT so
                // we still get WM_LBUTTONDOWN there.
                float b_size = (float)rect.bottom * 0.08f + (float)rect.bottom * 0.04f;
                if (pt.x > rect.right - b_size && pt.y < b_size) return HTCLIENT;

                if (top && left)     return HTTOPLEFT;
                if (top && right)    return HTTOPRIGHT;
                if (bottom && left)  return HTBOTTOMLEFT;
                if (bottom && right) return HTBOTTOMRIGHT;
                if (top)             return HTTOP;
                if (bottom)          return HTBOTTOM;
                if (left)            return HTLEFT;
                if (right)           return HTRIGHT;

                // Thin title-bar strip just below the top resize edge -- drag
                // here to move the window. Everywhere else returns HTCLIENT so
                // the main canvas receives left-clicks for sphere rotation.
                const int title_strip = 22;
                if (pt.y < border + title_strip) return HTCAPTION;

                return HTCLIENT;
            }
            return DefWindowProc(hwnd, msg, wparam, lparam);
        }
    }
    return DefWindowProc(hwnd, msg, wparam, lparam);
}

Window::Window(Config config) : config_(config), width_(config.width), height_(config.height) {}

Window::~Window() {
    if (hrc_) wglDeleteContext((HGLRC)hrc_);
    if (hdc_) ReleaseDC((HWND)hwnd_, (HDC)hdc_);
    if (hwnd_) DestroyWindow((HWND)hwnd_);
}

bool Window::init() {
    HINSTANCE hinst = GetModuleHandle(nullptr);

    WNDCLASSEXA wc = {};
    wc.cbSize = sizeof(WNDCLASSEXA);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
    wc.lpfnWndProc = window_proc;
    wc.hInstance = hinst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = "sonividensWindowClass";

    if (!RegisterClassExA(&wc)) return false;

    DWORD style = WS_OVERLAPPEDWINDOW | WS_VISIBLE;
    // WS_EX_LAYERED is required for SetLayeredWindowAttributes (opacity + colour
    // key transparency). It's safe in both borderless and windowed modes.
    DWORD exStyle = WS_EX_LAYERED;
    if (config_.borderless) {
        style = WS_POPUP | WS_VISIBLE;
        exStyle |= WS_EX_TOPMOST;
    }

    RECT rect = {0, 0, width_, height_};
    AdjustWindowRectEx(&rect, style, FALSE, exStyle);

    int winW = rect.right - rect.left;
    int winH = rect.bottom - rect.top;

    // Position in top-right with a 40px margin
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int xPos = screenW - winW - 40;
    int yPos = 40;

    hwnd_ = CreateWindowExA(
        exStyle, wc.lpszClassName, config_.title.c_str(),
        style,
        xPos, yPos,
        winW, winH,
        nullptr, nullptr, hinst, &state_
    );

    if (!hwnd_) return false;

    state_.width = width_;
    state_.height = height_;
    state_.is_borderless = config_.borderless;

    // Initial aggressive rounding
    update_window_rounding((HWND)hwnd_, width_, height_, state_.is_borderless);

    hdc_ = GetDC((HWND)hwnd_);

    PIXELFORMATDESCRIPTOR pfd = {};
    pfd.nSize = sizeof(PIXELFORMATDESCRIPTOR);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    pfd.cStencilBits = 8;
    pfd.iLayerType = PFD_MAIN_PLANE;

    int pf = ChoosePixelFormat((HDC)hdc_, &pfd);
    SetPixelFormat((HDC)hdc_, pf, &pfd);

    hrc_ = wglCreateContext((HDC)hdc_);
    wglMakeCurrent((HDC)hdc_, (HGLRC)hrc_);

    if (!gl::init_gl_functions()) return false;

    // Initial layered attribs: fully opaque, colour key disabled. Calling this
    // once is required before SetLayeredWindowAttributes takes effect at all.
    apply_layered_attribs_();

    return true;
}

void Window::apply_layered_attribs_() {
    if (!hwnd_) return;
    // Parenthesize std::clamp to defeat the windows.h min/max macros that leak
    // through earlier includes regardless of NOMINMAX.
    BYTE  alpha = static_cast<BYTE>((std::clamp)(opacity_, 0.0f, 1.0f) * 255.0f + 0.5f);
    DWORD flags = LWA_ALPHA;
    if (color_key_enabled_) flags |= LWA_COLORKEY;
    // Magenta key -- chosen because no shader paints exactly (255, 0, 255)
    // except where it opts in via u_showBackground.
    SetLayeredWindowAttributes((HWND)hwnd_, RGB(255, 0, 255), alpha, flags);
}

void Window::set_opacity(float opacity) {
    opacity_ = (std::clamp)(opacity, 0.0f, 1.0f);
    apply_layered_attribs_();
}

void Window::set_background_transparent(bool enabled) {
    if (color_key_enabled_ == enabled) return;
    color_key_enabled_ = enabled;
    apply_layered_attribs_();
}

void Window::poll_events() {
    MSG msg;
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    width_ = state_.width;
    height_ = state_.height;

    // DIRECT POLLING: Frame-accurate mouse tracking bypasses potential event queue delays
    POINT pt;
    if (GetCursorPos(&pt)) {
        ScreenToClient((HWND)hwnd_, &pt);
        state_.mouse.x = pt.x;
        state_.mouse.y = pt.y;
    }
}

void Window::swap_buffers() {
    SwapBuffers((HDC)hdc_);
}

bool Window::should_close() const {
    return state_.should_close;
}

bool Window::was_key_pressed(int vkey) {
    for (auto it = state_.key_queue.begin(); it != state_.key_queue.end(); ++it) {
        if (*it == vkey) {
            state_.key_queue.erase(it);
            return true;
        }
    }
    return false;
}

bool Window::was_char_typed(wchar_t c) {
    for (auto it = state_.char_queue.begin(); it != state_.char_queue.end(); ++it) {
        if (*it == c) {
            state_.char_queue.erase(it);
            return true;
        }
    }
    return false;
}

void Window::clear_input() {
    state_.key_queue.clear();
    state_.char_queue.clear();
}

void Window::toggle_borderless() {
    state_.is_borderless = !state_.is_borderless;

    DWORD style = WS_VISIBLE;
    // Keep WS_EX_LAYERED in both modes so opacity / colour-key transparency
    // survive the toggle.
    DWORD exStyle = WS_EX_LAYERED;

    if (state_.is_borderless) {
        style |= WS_POPUP;
        exStyle |= WS_EX_TOPMOST;
    } else {
        style |= WS_OVERLAPPEDWINDOW;
    }

    SetWindowLongPtr((HWND)hwnd_, GWL_STYLE, style);
    SetWindowLongPtr((HWND)hwnd_, GWL_EXSTYLE, exStyle);

    // Apply aggressive rounding
    update_window_rounding((HWND)hwnd_, state_.width, state_.height, state_.is_borderless);

    SetWindowPos((HWND)hwnd_, state_.is_borderless ? HWND_TOPMOST : HWND_NOTOPMOST,
                 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);

    // SetWindowLongPtr resets layered attribs -- restore them.
    apply_layered_attribs_();
}

} // namespace sonividens::render
