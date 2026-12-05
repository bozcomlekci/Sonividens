#pragma once

#include <string>
#include <cstdint>
#include <deque>

namespace sonividens::render {

class Window {
public:
    struct Config {
        std::string title = "sonividens";
        int width = 640;
        int height = 360;
        bool borderless = true;
    };

    struct MouseState {
        int x = 0;
        int y = 0;
        bool left_down = false;
        bool was_left_clicked = false;
        bool right_down = false;
    };

    struct WindowState {
        bool should_close = false;
        std::deque<int> key_queue;       // virtual-key codes (WM_KEYDOWN)
        std::deque<wchar_t> char_queue;  // typed characters (WM_CHAR)
        int width = 0;
        int height = 0;
        bool is_borderless = false;
        MouseState mouse;
    };

    explicit Window(Config config = {});
    ~Window();

    bool init();
    void poll_events();
    void swap_buffers();
    bool should_close() const;
    bool was_key_pressed(int vkey);
    // Typed character, after the keyboard layout is applied. Use this for
    // punctuation, whose virtual-key codes differ between layouts.
    bool was_char_typed(wchar_t c);
    // Drops keys and characters nothing consumed this frame, so a key
    // pressed on one visual does not fire later on another.
    void clear_input();
    void toggle_borderless();

    // Whole-window translucency via WS_EX_LAYERED + LWA_ALPHA. opacity in
    // [0.0, 1.0]; values are clamped here.
    void set_opacity(float opacity);

    // When true, pixels matching the colour key (magenta, RGB 255/0/255) are
    // rendered fully transparent by the compositor. Shaders opt-in by writing
    // that exact colour in background regions.
    void set_background_transparent(bool enabled);

    int width() const { return width_; }
    int height() const { return height_; }
    
    MouseState get_mouse_state() { 
        auto m = state_.mouse; 
        state_.mouse.was_left_clicked = false; 
        return m; 
    }

private:
    Config config_;
    void* hwnd_ = nullptr;
    void* hdc_ = nullptr;
    void* hrc_ = nullptr;
    WindowState state_;
    int width_ = 0;
    int height_ = 0;
    float opacity_ = 1.0f;
    bool color_key_enabled_ = false;

    void apply_layered_attribs_();
};

} // namespace sonividens::render
