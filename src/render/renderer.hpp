#pragma once

#include "render/field_visuals.hpp"
#include "render/geometry_visuals.hpp"
#include "render/visualizer.hpp"
#include <map>
#include <set>
#include <string>

namespace sonividens::render {

class VisualRenderer {
public:
    VisualRenderer();
    ~VisualRenderer();

    bool init();
    void render(const VisualState& state, int width, int height);

private:
    unsigned int vao_ = 0;
    unsigned int vbo_ = 0;
    unsigned int exit_button_program_ = 0;
    std::map<VisualShaderId, unsigned int> shader_programs_;
    std::set<VisualShaderId>               warned_missing_;
    GeometryVisuals                        geometry_;
    FieldVisuals                           field_;

    unsigned int compile_shader(const std::string& source, unsigned int type);
    unsigned int create_program(const std::string& vertex_source, const std::string& fragment_source);
};

} // namespace sonividens::render
