#include "render/renderer.hpp"
#include "render/gl.hpp"
#include <fstream>
#include <sstream>
#include <iostream>
#include <vector>

namespace sonividens::render {

static const char* VERTEX_SHADER_SOURCE = R"(
#version 330 core
layout (location = 0) in vec2 aPos;
void main() {
    gl_Position = vec4(aPos, 0.0, 1.0);
}
)";

namespace {

// Reads a text asset, searching the working directory and a few parents so
// the app runs from both the repo root and build/ subdirectories.
bool read_asset(const std::string& rel_path, std::string& text, std::string& found_path) {
    const char* prefixes[] = { "", "../", "../../", "../../../" };
    for (const char* prefix : prefixes) {
        std::string try_path = std::string(prefix) + rel_path;
        std::ifstream file(try_path);
        if (file.is_open()) {
            std::stringstream ss;
            ss << file.rdbuf();
            text       = ss.str();
            found_path = try_path;
            return true;
        }
    }
    return false;
}

} // namespace

VisualRenderer::VisualRenderer() {}

VisualRenderer::~VisualRenderer() {
    // Cleanup shaders and buffers if needed
}

bool VisualRenderer::init() {
    using namespace gl;

    std::cout << "[gpu] Vendor:   " << glGetString(GL_VENDOR) << std::endl;
    std::cout << "[gpu] Renderer: " << glGetString(GL_RENDERER) << std::endl;
    std::cout << "[gpu] Version:  " << glGetString(GL_VERSION) << std::endl;

    float vertices[] = {
        -1.0f,  1.0f,
        -1.0f, -1.0f,
         1.0f, -1.0f,
        -1.0f,  1.0f,
         1.0f, -1.0f,
         1.0f,  1.0f
    };

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    // Load all shaders; log success/failure so a silent compile error is visible.
    auto load_and_create = [&](VisualShaderId id) {
        std::string name(VisualizerDirector::shader_name(id));
        std::string rel_path(VisualizerDirector::shader_path(id));
        std::string path;
        std::string source;
        if (!read_asset(rel_path, source, path)) {
            std::cerr << "[shader] failed to find: " << rel_path << " (tried multiple parent dirs)" << std::endl;
            return;
        }

        unsigned int prog = create_program(VERTEX_SHADER_SOURCE, source);
        if (prog != 0) {
            shader_programs_[id] = prog;
            std::cout << "[shader] loaded: " << name << " from " << path << std::endl;
        } else {
            std::cerr << "[shader] failed to build: " << name << std::endl;
        }
    };

    load_and_create(VisualShaderId::AudioSphereTransparent);
    load_and_create(VisualShaderId::SpectrumBars);
    load_and_create(VisualShaderId::CRTScope);
    load_and_create(VisualShaderId::PixelMosaic);
    load_and_create(VisualShaderId::AuroraRibbon);
    load_and_create(VisualShaderId::BloomTunnel);
    load_and_create(VisualShaderId::Kaleidoscope);
    load_and_create(VisualShaderId::PlasmaField);
    load_and_create(VisualShaderId::Mandelbrot2D);
    load_and_create(VisualShaderId::Mandelbrot3D);
    load_and_create(VisualShaderId::HalvorsenAttractor);
    load_and_create(VisualShaderId::LorenzAttractor);
    load_and_create(VisualShaderId::AizawaAttractor);
    load_and_create(VisualShaderId::ThomasAttractor);
    load_and_create(VisualShaderId::DadrasAttractor);
    load_and_create(VisualShaderId::FourierEpicycles);
    load_and_create(VisualShaderId::Harmonograph);
    load_and_create(VisualShaderId::PendulumFan);
    load_and_create(VisualShaderId::ChladniPlate);
    load_and_create(VisualShaderId::Phyllotaxis);
    load_and_create(VisualShaderId::ReactionDiffusion);
    load_and_create(VisualShaderId::SpectrumRidgeline);
    load_and_create(VisualShaderId::AudioSphereEarth);

    // Geometry visuals (attractors, ...) draw lines and points over their
    // backdrop with one shared program.
    {
        std::string vs, fs, vs_path, fs_path;
        if (read_asset("assets/shaders/line_art.vert", vs, vs_path) &&
            read_asset("assets/shaders/line_art.frag", fs, fs_path) &&
            geometry_.init(create_program(vs, fs))) {
            std::cout << "[shader] loaded: line_art from " << vs_path << std::endl;
        } else {
            std::cerr << "[shader] failed to build: line_art (geometry visuals will show their backdrop only)" << std::endl;
        }
    }

    if (shader_programs_.empty()) {
        std::cerr << "[renderer] error: NO shaders were successfully loaded. Application cannot render." << std::endl;
        return false;
    }

    // Initialize Exit Button Overlay Shader
    const char* OVERLAY_FRAG_SOURCE = R"(
        #version 330 core
        out vec4 fragColor;
        uniform vec2  u_resolution;
        uniform float u_alpha;
        void main() {
            float b_size = u_resolution.y * 0.08;
            float margin = b_size * 0.5;
            vec2 cross_p = (gl_FragCoord.xy - u_resolution.xy + vec2(margin + b_size/2.0, b_size/2.0 + margin)) / (b_size / 2.0);
            float d_x = min(abs(cross_p.x - cross_p.y), abs(cross_p.x + cross_p.y));
            float x_mask = smoothstep(0.25, 0.08, d_x) * step(length(cross_p), 1.0);
            if (x_mask < 0.01) discard;
            fragColor = vec4(1.0, 0.1, 0.1, x_mask * u_alpha);
        }
    )";
    exit_button_program_ = create_program(VERTEX_SHADER_SOURCE, OVERLAY_FRAG_SOURCE);

    return true;
}

void VisualRenderer::render(const VisualState& state, int width, int height) {
    using namespace gl;

    glViewport(0, 0, width, height);
    
    // Clear to a visible dark blue so we can distinguish "shader not running" 
    // from "window not swapping" or "GPU hang".
    glClearColor(0.05f, 0.1f, 0.2f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    auto it = shader_programs_.find(state.shader);
    if (it == shader_programs_.end()) {
        // Selected shader failed to build at startup. Warn once so the user
        // knows the visible frame is a substitute, not the real shader.
        if (warned_missing_.insert(state.shader).second) {
            std::cerr << "[shader] WARNING: '"
                      << VisualizerDirector::shader_name(state.shader)
                      << "' did not load; falling back to '"
                      << (shader_programs_.empty()
                              ? "<none>"
                              : VisualizerDirector::shader_name(shader_programs_.begin()->first))
                      << "'\n";
        }
        if (shader_programs_.empty()) return;
        it = shader_programs_.begin();
    }

    unsigned int prog = it->second;
    glUseProgram(prog);

    auto set_float = [&](const char* name, float val) {
        glUniform1f(glGetUniformLocation(prog, name), val);
    };

    glUniform2f(glGetUniformLocation(prog, "u_resolution"), (float)width, (float)height);
    set_float("u_time", (float)state.uniforms.time_seconds);
    set_float("u_beatPulse", state.uniforms.beat_pulse);
    set_float("u_bassEnergy", state.uniforms.bass_energy);
    set_float("u_midEnergy", state.uniforms.mid_energy);
    set_float("u_highEnergy", state.uniforms.high_energy);
    set_float("u_onsetStrength", state.uniforms.onset_strength);
    set_float("u_pixelSize", state.uniforms.pixel_size);
    set_float("u_warpAmount", state.uniforms.warp_amount);
    set_float("u_bloomAmount", state.uniforms.bloom_amount);
    set_float("u_hueShift", state.uniforms.hue_shift);
    set_float("u_vignette", state.uniforms.vignette);
    set_float("u_bandSubBass", state.uniforms.band_sub_bass);
    set_float("u_bandBass",     state.uniforms.band_bass);
    set_float("u_bandLowMid",   state.uniforms.band_low_mid);
    set_float("u_bandMid",      state.uniforms.band_mid);
    set_float("u_bandPresence", state.uniforms.band_presence);
    set_float("u_bandHigh",     state.uniforms.band_high);
    set_float("u_rotYaw",       state.uniforms.rot_yaw);
    set_float("u_rotPitch",     state.uniforms.rot_pitch);
    set_float("u_showBackground", state.uniforms.show_background);
    if (GeometryVisuals::handles(it->first)) {
        const auto accent = geometry_.accent(it->first, state.uniforms.geometry);
        glUniform3f(glGetUniformLocation(prog, "u_accent"), accent[0], accent[1], accent[2]);
    }
    // Field visuals step their simulation and bind it as a texture.
    const bool field = FieldVisuals::handles(it->first);
    if (field) field_.prepare(it->first, state.uniforms, prog);

    {
        const int loc = glGetUniformLocation(prog, "u_spectrum");
        if (loc >= 0) {
            glUniform1fv(loc,
                         static_cast<GLsizei>(state.uniforms.spectrum.size()),
                         state.uniforms.spectrum.data());
        }
    }
    
    {
        const int loc = glGetUniformLocation(prog, "u_waveHistory");
        if (loc >= 0) {
            glUniform1fv(loc, 64, state.uniforms.wave_history.data());
        }
    }
    
    {
        const int loc = glGetUniformLocation(prog, "u_freqHistory");
        if (loc >= 0) {
            glUniform1fv(loc, 64, state.uniforms.freq_history.data());
        }
    }
    
    {
        const int loc = glGetUniformLocation(prog, "u_phaseHistory");
        if (loc >= 0) {
            glUniform1fv(loc, 64, state.uniforms.phase_history.data());
        }
    }

    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    if (field) FieldTexture::unbind();

    if (GeometryVisuals::handles(it->first) && geometry_.ready()) {
        geometry_.render(it->first, state.uniforms, width, height);
    }

    // Render Overlay (Exit Button)
    if (state.uniforms.exit_button_alpha > 0.01f && exit_button_program_ != 0) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(exit_button_program_);
        glUniform2f(glGetUniformLocation(exit_button_program_, "u_resolution"), (float)width, (float)height);
        glUniform1f(glGetUniformLocation(exit_button_program_, "u_alpha"), state.uniforms.exit_button_alpha);
        glBindVertexArray(vao_);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glDisable(GL_BLEND);
    }
}

unsigned int VisualRenderer::compile_shader(const std::string& source, unsigned int type) {
    using namespace gl;
    unsigned int shader = glCreateShader(type);
    const char* src = source.c_str();
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);

    int success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetShaderInfoLog(shader, 512, nullptr, infoLog);
        std::cerr << "shader compilation error: " << infoLog << std::endl;
        return 0;
    }
    return shader;
}

unsigned int VisualRenderer::create_program(const std::string& vertex_source, const std::string& fragment_source) {
    using namespace gl;
    unsigned int vs = compile_shader(vertex_source, GL_VERTEX_SHADER);
    unsigned int fs = compile_shader(fragment_source, GL_FRAGMENT_SHADER);
    if (vs == 0 || fs == 0) return 0;

    unsigned int program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);

    int success;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetProgramInfoLog(program, 512, nullptr, infoLog);
        std::cerr << "program linking error: " << infoLog << std::endl;
        return 0;
    }
    return program;
}

} // namespace sonividens::render
