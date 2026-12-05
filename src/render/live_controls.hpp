#pragma once

// The live controls (keys [ ] - = , . C T 0, kept in GeometryControls):
// which of them each visual uses, and the console line describing them.
// App applies a key only to a visual that uses it, so an unused key never
// changes a shared setting behind the user's back.

#include "render/geometry_controls.hpp"
#include "render/visualizer.hpp"

#include <string>

namespace sonividens::render {

struct ControlUse {
    const char* count  = nullptr;  // what [ ] set ("points", "circles", ...); nullptr: [ ] unused
    bool        trails = false;    // - = (on spectrum_ridgeline, the number of lines)
    bool        speed  = false;    // , .
    bool        palette = false;   // C
    const char* rotate = nullptr;  // what T toggles ("auto-rotate", "swirl"); nullptr: T unused

    bool any() const { return count || trails || speed || palette || rotate; }
};

// The controls `id` uses: none for the visuals that are only a shader.
ControlUse control_use(VisualShaderId id);

// What [ ] set on `id` (points, circles, ...), or 0 if it ignores them.
int control_count(VisualShaderId id, const GeometryControls& controls);

// One line describing the controls as `id` uses them, e.g.
// "circles 20 | trails 1.00x | speed 1.00x | palette native | auto-rotate on".
std::string describe_controls(VisualShaderId id, const GeometryControls& controls);

} // namespace sonividens::render
