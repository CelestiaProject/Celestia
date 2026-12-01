// stellarclass.h
//
// Copyright (C) 2001, Chris Laurel <claurel@shatters.net>
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

#include <fmt/format.h>

#include <celutil/fmtutil.h>

namespace celestia::engine
{

enum class SpectralClass : std::uint8_t
{
    Unknown = 0,
    _FirstNormal,
    O = _FirstNormal,
    B,
    A,
    F,
    G,
    K,
    M,
    L,
    T,
    Y,
    S,
    C,
    R,
    N,
    WO,
    WC,
    WN,
    _FirstWhiteDwarf,
    D = _FirstWhiteDwarf,
    DA,
    DB,
    DC,
    DO,
    DQ,
    DX,
    DZ,
    _FirstExotic,
    NeutronStar = _FirstExotic,
    _FirstNoTexture,
    BlackHole = _FirstNoTexture,
    Barycenter,
    _Count,
};

enum class SpectralSubclass : std::uint8_t
{
    C0 = 0,
    C1 = 1,
    C2 = 2,
    C3 = 3,
    C4 = 4,
    C5 = 5,
    C6 = 6,
    C7 = 7,
    C8 = 8,
    C9 = 9,
    Unknown,
    _Count,
};

enum class LuminosityClass : std::uint8_t
{
    Ia0 = 0,
    Ia,
    Ib,
    II,
    III,
    IV,
    V,
    VI,
    Unknown,
    _Count,
};

class StellarClass
{
public:
    enum class Category
    {
        Unknown,
        Normal,
        WhiteDwarf,
        NeutronStar,
        BlackHole,
        Barycenter,
    };

    static constexpr auto NormalClassCount = static_cast<std::size_t>(SpectralClass::_FirstWhiteDwarf)
                                           - static_cast<std::size_t>(SpectralClass::_FirstNormal);
    static constexpr auto WhiteDwarfClassCount = static_cast<std::size_t>(SpectralClass::_FirstExotic)
                                               - static_cast<std::size_t>(SpectralClass::_FirstWhiteDwarf);

    constexpr StellarClass() = default;
    constexpr explicit StellarClass(SpectralClass spectralClass,
                                    SpectralSubclass subclass = SpectralSubclass::Unknown,
                                    LuminosityClass luminosityClass = LuminosityClass::Unknown) :
        m_spectralClass(spectralClass),
        m_subclass(subclass),
        m_luminosityClass(luminosityClass)
    {
        if (m_spectralClass < SpectralClass::_FirstNormal || m_spectralClass >= SpectralClass::_FirstExotic)
            m_subclass = SpectralSubclass::Unknown;

        if (m_spectralClass < SpectralClass::_FirstNormal || m_spectralClass >= SpectralClass::_FirstWhiteDwarf)
            m_luminosityClass = LuminosityClass::Unknown;
    }

    constexpr Category getCategory() const noexcept
    {
        switch (m_spectralClass)
        {
        case SpectralClass::Unknown: return Category::Unknown;
        case SpectralClass::NeutronStar: return Category::NeutronStar;
        case SpectralClass::BlackHole: return Category::BlackHole;
        case SpectralClass::Barycenter: return Category::Barycenter;
        default:
            return m_spectralClass < SpectralClass::_FirstWhiteDwarf
                ? Category::Normal
                : Category::WhiteDwarf;
        }
    }

    constexpr SpectralClass getSpectralClass() const noexcept { return m_spectralClass; }
    constexpr SpectralSubclass getSubclass() const { return m_subclass; }
    constexpr LuminosityClass getLuminosityClass() const { return m_luminosityClass; }

    static StellarClass parse(std::string_view);

    static SpectralClass parseSpectralClass(std::string_view& st, bool hasLuminosityPrefix);
    static SpectralSubclass parseSubclass(std::string_view& st, bool allowDecimal);
    static LuminosityClass parseLuminosityPrefix(std::string_view& st);
    static LuminosityClass parseLuminosityClass(std::string_view& st, bool allowCompatibilityNames);

    // methods for StarDB Ver. 0x0100
    std::uint16_t packV1() const;
    static std::optional<StellarClass> unpackV1(std::uint16_t);

private:
    SpectralClass m_spectralClass{ SpectralClass::Unknown };
    SpectralSubclass m_subclass : 4 { SpectralSubclass::Unknown };
    LuminosityClass m_luminosityClass : 4 { LuminosityClass::Unknown };
};

} // end namespace celestia::engine

template<>
struct fmt::formatter<celestia::engine::StellarClass>
{
private:
    bool m_display{ false };

public:
    constexpr auto parse(auto& ctx)
    {
        auto it = ctx.begin();
        if (it == ctx.end())
            return it;

        switch (*it)
        {
        case '}': return it;
        case 'd': m_display = true; ++it; break;
        case 's': m_display = false; ++it; break;
        default: celestia::util::fmtParseError(ctx, "Invalid StellarClass format"); break;
        }

        if (it != ctx.end() && *it != '}')
            celestia::util::fmtParseError(ctx, "Invalid StellarClass format");

        return it;
    }

    format_context::iterator format(const celestia::engine::StellarClass&, format_context&) const;
};
