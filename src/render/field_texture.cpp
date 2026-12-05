#include "render/field_texture.hpp"

#include "render/gl.hpp"

namespace sonividens::render {

// Texture objects are OpenGL 1.1, which every GL library exports directly,
// so these calls need no loaded function pointers.

void FieldTexture::upload(const std::uint8_t* data, int width, int height, bool repeat) {
    if (width <= 0 || height <= 0) return;
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    if (id_ == 0) glGenTextures(1, &id_);
    glBindTexture(GL_TEXTURE_2D, id_);
    if (width != width_ || height != height_ || repeat != repeat_) {
        const GLint wrap = repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, width, height, 0, GL_RED, GL_UNSIGNED_BYTE, data);
        width_  = width;
        height_ = height;
        repeat_ = repeat;
    } else {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RED, GL_UNSIGNED_BYTE, data);
    }
}

void FieldTexture::upload_row(int y, const std::uint8_t* data) {
    if (id_ == 0 || y < 0 || y >= height_) return;
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glBindTexture(GL_TEXTURE_2D, id_);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, y, width_, 1, GL_RED, GL_UNSIGNED_BYTE, data);
}

void FieldTexture::bind() const {
    glBindTexture(GL_TEXTURE_2D, id_);
}

void FieldTexture::unbind() {
    glBindTexture(GL_TEXTURE_2D, 0);
}

} // namespace sonividens::render
