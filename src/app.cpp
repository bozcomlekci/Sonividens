#include "app.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <initializer_list>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "audio/fft.hpp"
#include "render/live_controls.hpp"
#include "render/visualizer.hpp"

namespace sonividens {

App::App()
    : conductor_(core::TransportState {.song_time_seconds = 0.0, .bpm = 120.0, .beats_per_bar = 4, .subdivisions_per_beat = 4}),
      command_buffer_(8) {
    matcher_.add_pattern({"march", {game::Syllable::Pata, game::Syllable::Pata, game::Syllable::Pata, game::Syllable::Pon}});
    matcher_.add_pattern({"attack", {game::Syllable::Pon, game::Syllable::Pon, game::Syllable::Pata, game::Syllable::Pon}});
}

int App::run() {
    if (!audio::FFT::self_test()) {
        std::cerr << "FFT self-test failed; aborting.\n";
        return 2;
    }
    std::cout << "FFT self-test: OK\n";

    if (!window_.init()) {
        std::cerr << "failed to initialize window\n";
        return 1;
    }
    if (!renderer_.init()) {
        std::cerr << "failed to initialize renderer\n";
        return 1;
    }

    const auto devices = audio::LiveCapture::enumerate_render_devices();
    if (devices.empty()) {
        std::cerr << "no audio output devices found; visuals will run idle.\n";
    } else {
        for (const auto& d : devices) {
            if (d.is_default) {
                std::cout << "using default output device: " << d.friendly_name << '\n';
                break;
            }
        }
        if (!live_capture_.start({})) {
            std::cerr << "live capture failed to start; visuals will run idle.\n";
        }
    }

    using clock = std::chrono::steady_clock;
    const auto                    t0 = clock::now();
    auto                          next_frame = clock::now();
    const auto                    frame_duration = std::chrono::microseconds(16667); // 60 FPS target
    render::VisualizerDirector    visualizer;

    while (!window_.should_close()) {
        window_.poll_events();

        // High-precision frame pacing
        auto now = clock::now();
        if (now < next_frame) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            continue;
        }
        next_frame += frame_duration;
        if (next_frame < now) next_frame = now + frame_duration;

        const double elapsed = std::chrono::duration<double>(clock::now() - t0).count();

        auto frame = live_capture_.latest();

        if (window_.was_key_pressed(VK_UP)) {
            audio_sensitivity_ = std::min(audio_sensitivity_ * 1.25f, 4.0f);
            std::cout << "[sensitivity] " << audio_sensitivity_ << "x\n";
        }
        if (window_.was_key_pressed(VK_DOWN)) {
            audio_sensitivity_ = std::max(audio_sensitivity_ / 1.25f, 0.25f);
            std::cout << "[sensitivity] " << audio_sensitivity_ << "x\n";
        }
        const float s = audio_sensitivity_;
        frame.rms            *= s;
        frame.beat_strength  *= s;
        frame.onset_strength *= s;
        frame.spectral_flux  *= s;
        frame.bands.sub_bass *= s;
        frame.bands.bass     *= s;
        frame.bands.low_mid  *= s;
        frame.bands.mid      *= s;
        frame.bands.presence *= s;
        frame.bands.high     *= s;
        for (auto& v : frame.spectrum) v *= s;

        auto visual = visualizer.evaluate(frame, /*section=*/nullptr, elapsed);

        // --- Exit Button & Mouse Logic ---
        auto ms = window_.get_mouse_state();

        // --- Sphere rotation: left- (or right-) mouse drag w/ momentum -------
        // The main client area is now HTCLIENT (only the thin top strip stays
        // HTCAPTION for window-move), so plain left-drag rotates the sphere.
        // Right-drag does the same, useful when the cursor is near the title
        // strip. Velocity tracks drag rate while held; on release it decays
        // exponentially -- that's the momentum the user asked for.
        constexpr float kRotSens = 0.005f;   // radians per pixel
        constexpr float kRotDecay = 0.93f;   // per 60 Hz frame
        const float     dt        = 1.0f / 60.0f;
        const bool      drag_held = ms.left_down || ms.right_down;
        if (drag_held) {
            if (sphere_was_drag_) {
                const float dx = static_cast<float>(ms.x - sphere_prev_mx_);
                const float dy = static_cast<float>(ms.y - sphere_prev_my_);
                // Light low-pass so a single noisy frame can't kill momentum.
                const float new_vyaw   =  (dx * kRotSens) / dt;
                const float new_vpitch = -(dy * kRotSens) / dt;
                sphere_vyaw_   = 0.55f * sphere_vyaw_   + 0.45f * new_vyaw;
                sphere_vpitch_ = 0.55f * sphere_vpitch_ + 0.45f * new_vpitch;
            }
            sphere_prev_mx_  = ms.x;
            sphere_prev_my_  = ms.y;
            sphere_was_drag_ = true;
        } else {
            sphere_was_drag_ = false;
            sphere_vyaw_   *= kRotDecay;
            sphere_vpitch_ *= kRotDecay;
        }
        sphere_yaw_   += sphere_vyaw_   * dt;
        sphere_pitch_  = std::clamp(sphere_pitch_ + sphere_vpitch_ * dt, -1.4f, 1.4f);

        visual.uniforms.rot_yaw   = sphere_yaw_;
        visual.uniforms.rot_pitch = sphere_pitch_;

        // Relative scaling: button size is roughly 8% of window height
        float button_size = std::max(20.0f, (float)window_.height() * 0.08f);
        float margin = button_size * 0.5f;
        
        bool near_exit = (ms.x > window_.width() - (button_size + margin * 2.0f) && ms.y < (button_size + margin * 2.0f));
        
        static float exit_alpha = 0.0f;
        if (near_exit) exit_alpha = std::min(exit_alpha + 0.1f, 1.0f);
        else           exit_alpha = std::max(exit_alpha - 0.05f, 0.0f);
        
        visual.uniforms.exit_button_alpha = exit_alpha;
        
        // Handle exit click
        if (near_exit && ms.was_left_clicked) {
            break; // Exit app loop
        }

        // Update CRT wave history (rolling buffer with dampening)
        static std::array<float, 64> wave_buf {};
        static std::array<float, 64> freq_buf {};
        static std::array<float, 64> phase_buf {};
        static float smooth_rms = 0.0f;
        static float smooth_freq = 10.0f;
        static float accumulated_phase = 0.0f;
        
        // Damping factors
        smooth_rms  = smooth_rms * 0.65f + (frame.rms * 2.0f) * 0.35f;
        float target_freq = 6.0f + 40.0f * frame.bands.high + 25.0f * frame.onset_strength;
        smooth_freq = smooth_freq * 0.8f + target_freq * 0.2f;
        
        // PHASE INTEGRATION: 
        // Only advance the phase when there is sound (rms).
        // This makes the wave "move" only when music is playing.
        accumulated_phase += (smooth_rms + 0.01f) * 1.5f; 

        // Shift history left
        for (int i = 63; i > 0; --i) {
            wave_buf[i]  = wave_buf[i-1];
            freq_buf[i]  = freq_buf[i-1];
            phase_buf[i] = phase_buf[i-1];
        }
        
        wave_buf[0]  = std::clamp(smooth_rms, 0.0f, 1.0f);
        freq_buf[0]  = std::clamp(smooth_freq, 4.0f, 80.0f);
        phase_buf[0] = accumulated_phase;
        
        visual.uniforms.wave_history = wave_buf;
        visual.uniforms.freq_history = freq_buf;
        visual.uniforms.phase_history = phase_buf;

        const auto base = shader_override_.value_or(visual.shader);
        if (window_.was_key_pressed(VK_RIGHT)) {
            shader_override_ = render::next_shader(base);
            std::cout << "[shader] -> " << render::VisualizerDirector::shader_name(*shader_override_) << '\n';
        }
        if (window_.was_key_pressed(VK_LEFT)) {
            shader_override_ = render::prev_shader(base);
            std::cout << "[shader] -> " << render::VisualizerDirector::shader_name(*shader_override_) << '\n';
        }
        if (window_.was_key_pressed('R')) {
            shader_override_ = render::random_shader();
            std::cout << "[shader] -> " << render::VisualizerDirector::shader_name(*shader_override_) << " (random)\n";
        }
        if (window_.was_key_pressed(VK_F5)) {
            shader_override_ = render::VisualShaderId::AudioSphereEarth;
            std::cout << "[shader] -> audio_sphere_earth (forced)\n";
        }
        // 'W' = widget mode (was 'B' before B was reassigned to background).
        if (window_.was_key_pressed('W')) {
            window_.toggle_borderless();
            std::cout << "[window] toggled widget mode\n";
        }
        // 'Q' / 'E' adjust whole-window opacity in 0.1 steps.
        if (window_.was_key_pressed('Q')) {
            app_opacity_ = std::max(app_opacity_ - 0.10f, 0.20f);
            window_.set_opacity(app_opacity_);
            std::cout << "[opacity] " << app_opacity_ << '\n';
        }
        if (window_.was_key_pressed('E')) {
            app_opacity_ = std::min(app_opacity_ + 0.10f, 1.00f);
            window_.set_opacity(app_opacity_);
            std::cout << "[opacity] " << app_opacity_ << '\n';
        }
        // 'B' toggles shader background. Off => suitable shaders paint the
        // colour-key colour, which the layered window turns transparent.
        if (window_.was_key_pressed('B')) {
            show_background_ = !show_background_;
            window_.set_background_transparent(!show_background_);
            std::cout << "[background] " << (show_background_ ? "on" : "off") << '\n';
        }
        visual.uniforms.show_background = show_background_ ? 1.0f : 0.0f;

        if (shader_override_) visual.shader = *shader_override_;

        handle_geometry_keys_(visual.shader);
        visual.uniforms.geometry = geometry_controls_;

        static int last_w = 0, last_h = 0;
        if (window_.width() != last_w || window_.height() != last_h) {
            last_w = window_.width();
            last_h = window_.height();
            std::cerr << "[app] size change detected: " << last_w << "x" << last_h << std::endl;
        }

        if (last_w > 0 && last_h > 0) {
            renderer_.render(visual, last_w, last_h);
            window_.swap_buffers();
        }

        // Keys nothing handled this frame are dropped rather than queued.
        window_.clear_input();
    }

    live_capture_.stop();
    return 0;
}

void App::handle_geometry_keys_(render::VisualShaderId shader) {
    // Punctuation and '0' are read as typed characters, so they work on any
    // keyboard layout; letters use virtual keys like the other controls.
    auto typed = [&](std::initializer_list<wchar_t> chars) {
        bool any = false;
        for (wchar_t c : chars) any = window_.was_char_typed(c) || any;
        return any;
    };
    // A key the current visual has no use for leaves the shared setting
    // alone, so it doesn't change later on another visual.
    const render::ControlUse use    = render::control_use(shader);
    const char*              unused = nullptr;
    render::GeometryControls c      = geometry_controls_;
    bool hit = false;
    auto apply = [&](bool used, const char* keys, auto&& change) {
        if (used) change(); else unused = keys;
        hit = true;
    };
    if (typed({L'['}))                apply(use.count != nullptr, "[ ]", [&] { c.fewer_leads(); });
    if (typed({L']'}))                apply(use.count != nullptr, "[ ]", [&] { c.more_leads(); });
    if (typed({L'-'}))                apply(use.trails,  "- =", [&] { c.shorter_trails(); });
    if (typed({L'=', L'+'}))          apply(use.trails,  "- =", [&] { c.longer_trails(); });
    if (typed({L',', L'<'}))          apply(use.speed,   ", .", [&] { c.slower(); });
    if (typed({L'.', L'>'}))          apply(use.speed,   ", .", [&] { c.faster(); });
    if (window_.was_key_pressed('C')) apply(use.palette, "C",   [&] { c.next_palette(); });
    if (window_.was_key_pressed('T')) apply(use.rotate != nullptr, "T", [&] { c.toggle_auto_rotate(); });
    if (typed({L'0'}))                apply(true,        "0",   [&] { c.reset(); });
    if (!hit) return;

    if (!use.any()) {
        std::cout << "[controls] these keys control the attractor, math and pattern visuals\n";
        return;
    }
    if (unused) {
        std::cout << "[controls] " << render::VisualizerDirector::shader_name(shader) << " ignores " << unused
                  << '\n';
    }
    geometry_controls_ = c;
    std::cout << "[controls] " << render::describe_controls(shader, c) << '\n';
}

} // namespace sonividens
