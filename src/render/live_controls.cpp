#include "render/live_controls.hpp"

#include "render/field_visuals.hpp"
#include "render/math_visuals.hpp"
#include "render/visual_util.hpp"

#include <iomanip>
#include <sstream>

namespace sonividens::render {

ControlUse control_use(VisualShaderId id) {
    switch (id) {
        case VisualShaderId::HalvorsenAttractor:
        case VisualShaderId::LorenzAttractor:
        case VisualShaderId::AizawaAttractor:
        case VisualShaderId::ThomasAttractor:
        case VisualShaderId::DadrasAttractor:
            return {"points", true, true, true, "auto-rotate"};
        case VisualShaderId::FourierEpicycles:
            return {"circles", true, true, true, "auto-rotate"};
        case VisualShaderId::Harmonograph:  // a single pen
            return {nullptr, true, true, true, "auto-rotate"};
        case VisualShaderId::PendulumFan:   // gravity points down
            return {"pendulums", true, true, true, nullptr};
        case VisualShaderId::ChladniPlate:  // sand has no trails, and the plate does not spin
            return {"grains", false, true, true, nullptr};
        case VisualShaderId::Phyllotaxis:   // seeds have no trails
            return {"seeds", false, true, true, "auto-rotate"};
        case VisualShaderId::ReactionDiffusion:
            return {nullptr, false, true, true, "swirl"};
        case VisualShaderId::SpectrumRidgeline:  // - = set the number of lines
            return {nullptr, true, true, true, nullptr};
        default:
            return {};
    }
}

int control_count(VisualShaderId id, const GeometryControls& controls) {
    switch (id) {
        case VisualShaderId::FourierEpicycles: return EpicycleVisual::circle_count(controls);
        case VisualShaderId::PendulumFan:      return PendulumFanVisual::pendulum_count(controls);
        case VisualShaderId::ChladniPlate:     return ChladniVisual::grain_count(controls);
        case VisualShaderId::Phyllotaxis:      return PhyllotaxisVisual::seed_count(controls);
        default: return control_use(id).count ? visual_util::lead_count(controls) : 0;
    }
}

std::string describe_controls(VisualShaderId id, const GeometryControls& controls) {
    const ControlUse   use = control_use(id);
    std::ostringstream line;
    line << std::fixed << std::setprecision(2);
    const char* sep  = "";
    auto        next = [&]() -> std::ostringstream& {
        line << sep;
        sep = " | ";
        return line;
    };
    if (use.count) next() << use.count << ' ' << control_count(id, controls);
    if (use.trails) {
        if (id == VisualShaderId::SpectrumRidgeline) {
            next() << "lines " << SpectrumRidgelineVisual::line_count(controls);
        } else {
            next() << "trails " << controls.trail_scale() << 'x';
        }
    }
    if (use.speed) next() << "speed " << controls.speed_scale() << 'x';
    if (use.palette) next() << "palette " << control_palette(controls.palette).name;
    if (use.rotate) next() << use.rotate << (controls.auto_rotate ? " on" : " off");
    return line.str();
}

} // namespace sonividens::render
