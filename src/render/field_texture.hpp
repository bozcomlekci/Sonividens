#pragma once

// A one-channel 8-bit texture that the CPU fills, whole or row by row, and
// a fragment shader samples with linear filtering (texture unit 0). Needs a
// current GL context. Like the other GL objects here, it is not deleted: it
// lives as long as the renderer, and the context goes with it.

#include <cstdint>

namespace sonividens::render {

class FieldTexture {
public:
    // Creates the texture at this size, or resizes it, and uploads all of
    // it. `repeat` wraps the edges (for periodic data); otherwise they clamp.
    void upload(const std::uint8_t* data, int width, int height, bool repeat);
    // Replaces one row (y counted from the bottom). The texture must exist.
    void upload_row(int y, const std::uint8_t* data);
    // Binds the texture to unit 0, or unbinds whatever is bound there.
    void bind() const;
    static void unbind();

    bool ready() const { return id_ != 0; }
    int  width() const { return width_; }
    int  height() const { return height_; }

private:
    unsigned int id_     = 0;
    int          width_  = 0;
    int          height_ = 0;
    bool         repeat_ = false;
};

} // namespace sonividens::render
