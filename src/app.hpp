#pragma once

#include "audio/feature_bank.hpp"
#include "audio/live_capture.hpp"
#include "core/conductor.hpp"
#include "core/scheduler.hpp"
#include "game/command.hpp"
#include "game/scoring.hpp"
#include "render/window.hpp"
#include "render/renderer.hpp"
#include "render/visualizer.hpp"

#include <optional>

namespace sonividens {

class App {
public:
    App();
    int run();

private:
    // Applies the attractor control keys ([ ] - = , . C T 0) when `shader`
    // is a geometry visual, and logs the new settings.
    void handle_geometry_keys_(render::VisualShaderId shader);

    audio::FeatureBank                       feature_bank_;
    audio::LiveCapture                       live_capture_;
    core::Conductor                          conductor_;
    core::EventScheduler                     scheduler_;
    game::CommandBuffer                      command_buffer_;
    game::CommandMatcher                     matcher_;
    game::ScoreProcessor                     scoring_;
    render::Window                           window_;
    render::VisualRenderer                   renderer_;
    std::optional<render::VisualShaderId>    shader_override_;
    float                                    audio_sensitivity_ = 1.0f;
    float                                    app_opacity_       = 1.0f;
    bool                                     show_background_   = true;
    render::GeometryControls                 geometry_controls_;  // attractor keys

    // Sphere rotation driven by right-mouse drag, with momentum that decays
    // exponentially after release. Angles in radians.
    float                                    sphere_yaw_      = 0.0f;
    float                                    sphere_pitch_    = 0.0f;
    float                                    sphere_vyaw_     = 0.0f;
    float                                    sphere_vpitch_   = 0.0f;
    int                                      sphere_prev_mx_  = 0;
    int                                      sphere_prev_my_  = 0;
    bool                                     sphere_was_drag_ = false;
};

} // namespace sonividens
