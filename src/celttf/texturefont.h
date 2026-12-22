// texturefont.h
//
// Copyright (C) 2019-2022, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#pragma once

#include <memory>
#include <filesystem>
#include <string_view>

#include <Eigen/Core>

class Renderer;

namespace celestia::ttf
{

class FontCache;

struct TextureFontPrivate;
class TextureFont
{
private:
    struct CreateToken { explicit CreateToken() = default; };

public:
    static constexpr float kDefaultSize = 12.0f;

    explicit TextureFont(CreateToken, const std::shared_ptr<FontCache>&);
    ~TextureFont();

    static std::shared_ptr<TextureFont> load(const std::shared_ptr<FontCache>& fontCache,
                                             const std::filesystem::path& path,
                                             unsigned int index,
                                             float baseSize);

    void setMVPMatrices(const Eigen::Matrix4f &p,
                        const Eigen::Matrix4f &m = Eigen::Matrix4f::Identity());

    std::pair<float, float> render(std::u16string_view line, float xoffset = 0.0f, float yoffset = 0.0f) const;

    int getWidth(std::u16string_view) const;
    int getHeight() const;

    int  getMaxAscent() const;
    int  getMaxDescent() const;

    void bind();
    void unbind();
    void flush();
    bool update();

private:
    std::unique_ptr<TextureFontPrivate> m_impl;
    std::shared_ptr<FontCache> m_cache;
};

} // end namespace celestia::ttf
