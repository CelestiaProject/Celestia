// celx_misc.h
//
// Copyright (C) 2019, the Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#pragma once

#include "celx_internal.h"

class Texture;

namespace celestia::ttf
{
class TextureFont;
}

int celscript_from_string(lua_State* l, const char* script_text);
void CreateCelscriptMetaTable(lua_State* l);

template<>
struct CelxClassId<std::shared_ptr<celestia::ttf::TextureFont>>
{
    static constexpr int value = Celx_Font;
};

void CreateFontMetaTable(lua_State*);

void CreateImageMetaTable(lua_State*);

template<>
struct CelxClassId<Texture*>
{
    static constexpr int value = Celx_Texture;
};

void CreateTextureMetaTable(lua_State*);
