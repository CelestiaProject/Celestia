// stellarclass.cpp
//
// Copyright (C) 2001, Chris Laurel <claurel@shatters.net>
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "stellarclass.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <iterator>
#include <utility>
#include <variant>

#include <celutil/gettext.h>

using namespace std::string_view_literals;

namespace celestia::engine
{

namespace
{

SpectralClass
parseWhiteDwarf(std::string_view& st)
{
    if (st.empty())
        return SpectralClass::D;

    constexpr std::array wdTypeMap
    {
        std::make_pair('A', SpectralClass::DA),
        std::make_pair('B', SpectralClass::DB),
        std::make_pair('C', SpectralClass::DC),
        std::make_pair('O', SpectralClass::DO),
        std::make_pair('Q', SpectralClass::DQ),
        std::make_pair('X', SpectralClass::DX),
        std::make_pair('Z', SpectralClass::DZ),
    };

    auto it = std::ranges::find(wdTypeMap, st[0], [](const auto& m) { return m.first; });
    if (it == wdTypeMap.end())
        return SpectralClass::D;

    auto result = it->second;
    st.remove_prefix(1);
    if (st.empty())
        return result;

    // allow white dwarf subtypes (currently ignored)
    if (constexpr auto wdSubTypes = "ABCOQZXVPHE"sv;
        wdSubTypes.find(st[0]) != std::string_view::npos)
    {
        st.remove_prefix(1);
    }

    return result;
}

unsigned int
parseRoman(std::string_view& st)
{
    unsigned int result = 0;
    while (!st.empty())
    {
        switch (st[0])
        {
        case 'I':
            ++result;
            st.remove_prefix(1);
            if (result == 3 || result == 6)
                return result;
            break;

        case 'V':
            switch (result)
            {
            case 0: st.remove_prefix(1); result = 5; break;
            case 1: st.remove_prefix(1); return 4;
            default: return result;
            }
            break;

        default:
            return result;
        }
    }

    return result;
}

} // end unnamed namespace

std::uint16_t
StellarClass::packV1() const
{
    constexpr std::uint16_t unknownV1 = 0x0ca8;
    constexpr std::array<std::int8_t, static_cast<std::size_t>(SpectralClass::_Count)> spectralTypeMap
    {
        -1,   // Unknown
        0x00, // O
        0x01, // B
        0x02, // A
        0x03, // F
        0x04, // G
        0x05, // K
        0x06, // M
        0x0d, // L
        0x0e, // T
        -1,   // Y - not supported
        0x08, // S
        0x0f, // C
        0x07, // R
        0x09, // N
        -1,   // WO - not supported
        0x0a, // WC
        0x0b, // WN
        0x16, // D
        0x10, // DA
        0x11, // DB
        0x12, // DC
        0x13, // DO
        0x14, // DQ
        0x17, // DX
        0x15, // DZ
        0x20, // NeutronStar
        0x30, // BlackHole
        -1,   // Barycenter - not supported
    };

    std::uint16_t sc;
    if (auto highByte = spectralTypeMap[static_cast<std::size_t>(m_spectralClass)]; highByte >= 0)
        sc = static_cast<std::uint16_t>(highByte << 8); //NOSONAR(cpp:S6022)
    else
        return unknownV1;

    if (m_spectralClass >= SpectralClass::_FirstExotic)
        return sc;

    if (m_subclass >= SpectralSubclass::_Count)
    {
        assert(0);
        return unknownV1;
    }

    sc |= static_cast<std::uint16_t>(m_subclass) << 4;
    if (m_spectralClass >= SpectralClass::_FirstWhiteDwarf)
        return sc;

    if (m_luminosityClass >= LuminosityClass::_Count)
    {
        assert(0);
        return unknownV1;
    }

    sc |= static_cast<std::uint16_t>(m_luminosityClass);
    return sc;
}

std::optional<StellarClass>
StellarClass::unpackV1(std::uint16_t st)
{
    auto spectralClass = SpectralClass::Unknown;
    auto subclass = SpectralSubclass::Unknown;
    auto luminosityClass = LuminosityClass::Unknown;

    switch (st >> 12)
    {
    case 0: // Normal star
        {
            constexpr std::array<SpectralClass, 16> normalStarMap
            {
                SpectralClass::O, SpectralClass::B, SpectralClass::A, SpectralClass::F,
                SpectralClass::G, SpectralClass::K, SpectralClass::M, SpectralClass::R,
                SpectralClass::S, SpectralClass::N, SpectralClass::WC, SpectralClass::WN,
                SpectralClass::Unknown, SpectralClass::L, SpectralClass::T, SpectralClass::C,
            };

            spectralClass = normalStarMap[(st >> 8) & 0xf];

            if (auto subClassId = (st >> 4) & 0xf; subClassId < static_cast<int>(SpectralSubclass::_Count))
                subclass = static_cast<SpectralSubclass>(subClassId);
            else
                return std::nullopt;

            if (auto luminosityClassId = st & 0xf; luminosityClassId < static_cast<int>(LuminosityClass::_Count))
                luminosityClass = static_cast<LuminosityClass>(luminosityClassId);
            else
                return std::nullopt;
        }
        break;

    case 1: // White dwarf
        {
            constexpr std::array<SpectralClass, 8> whiteDwarfMap
            {
                SpectralClass::DA, SpectralClass::DB, SpectralClass::DC, SpectralClass::DO,
                SpectralClass::DQ, SpectralClass::DZ, SpectralClass::D, SpectralClass::DX,
            };

            if (auto spectralClassId = (st >> 8) & 0xf; spectralClassId < whiteDwarfMap.size())
                spectralClass = whiteDwarfMap[spectralClassId];
            else
                return std::nullopt;

            if (auto subClassId = (st >> 4) & 0xf; subClassId < static_cast<int>(SpectralSubclass::_Count))
                subclass = static_cast<SpectralSubclass>(subClassId);
            else
                return std::nullopt;
        }
        break;

    case 2: // Neutron star
        spectralClass = SpectralClass::NeutronStar;
        break;

    case 3: // Black hole
        spectralClass = SpectralClass::BlackHole;
        break;

    default:
        return std::nullopt;
    }

    return StellarClass(spectralClass, subclass, luminosityClass);
}

SpectralClass
StellarClass::parseSpectralClass(std::string_view& st, bool hasLuminosityPrefix)
{
    if (st.empty())
        return SpectralClass::Unknown;

    if (!hasLuminosityPrefix)
    {
        // white dwarfs and exotic star types cannot have luminosity prefixes
        switch (st[0])
        {
        case '?': st.remove_prefix(1); return SpectralClass::Unknown;
        case 'D': st.remove_prefix(1); return parseWhiteDwarf(st);
        case 'Q': st.remove_prefix(1); return SpectralClass::NeutronStar;
        case 'X': st.remove_prefix(1); return SpectralClass::BlackHole;
        default: break;
        }
    }

    constexpr std::array spectralTypeMap
    {
        std::make_pair('O', SpectralClass::O),
        std::make_pair('B', SpectralClass::B),
        std::make_pair('A', SpectralClass::A),
        std::make_pair('F', SpectralClass::F),
        std::make_pair('G', SpectralClass::G),
        std::make_pair('K', SpectralClass::K),
        std::make_pair('M', SpectralClass::M),
        std::make_pair('L', SpectralClass::L),
        std::make_pair('T', SpectralClass::T),
        std::make_pair('Y', SpectralClass::Y),
        std::make_pair('S', SpectralClass::S),
        std::make_pair('C', SpectralClass::C),
        std::make_pair('R', SpectralClass::R),
        std::make_pair('N', SpectralClass::N),
        std::make_pair('W', SpectralClass::WC),
    };

    auto it = std::ranges::find(spectralTypeMap, st[0], [](const auto& m) { return m.first; });
    if (it == spectralTypeMap.end())
        return SpectralClass::Unknown;

    auto result = it->second;
    st.remove_prefix(1);
    if (result == SpectralClass::WC && !st.empty())
    {
        switch (st[0])
        {
        case 'C': st.remove_prefix(1); return SpectralClass::WC;
        case 'N': st.remove_prefix(1); return SpectralClass::WN;
        case 'O': st.remove_prefix(1); return SpectralClass::WO;
        default: break;
        }
    }

    return result;
}

SpectralSubclass
StellarClass::parseSubclass(std::string_view& st, bool allowDecimal)
{
    if (st.empty() || st[0] < '0' || st[0] > '9')
        return SpectralSubclass::Unknown;

    auto result = static_cast<SpectralSubclass>(st[0] - '0');
    st.remove_prefix(1);
    if (!allowDecimal || st.size() < 2)
        return result;

    // we allow a single digit decimal subclass to be present
    if (st[0] == '.' && (st[1] >= '0' && st[1] <= '9'))
        st.remove_prefix(2);

    return result;
}

LuminosityClass
StellarClass::parseLuminosityPrefix(std::string_view& st)
{
    if (st.starts_with("sd"sv))
    {
        st.remove_prefix(2);
        return LuminosityClass::VI;
    }
    else if (st.starts_with('d'))
    {
        st.remove_prefix(1);
        return LuminosityClass::V;
    }

    return LuminosityClass::Unknown;
}

LuminosityClass
StellarClass::parseLuminosityClass(std::string_view& st, bool allowCompatibilityNames)
{
    if (st.empty())
        return LuminosityClass::Unknown;

    constexpr std::array romanMap
    {
        LuminosityClass::Unknown,
        LuminosityClass::Ib,
        LuminosityClass::II,
        LuminosityClass::III,
        LuminosityClass::IV,
        LuminosityClass::V,
        LuminosityClass::VI,
    };

    unsigned int roman = parseRoman(st);
    assert(roman < romanMap.size());
    LuminosityClass result = romanMap[roman];
    if (result == LuminosityClass::Unknown || st.empty())
        return result;

    // Consume the luminosity subclasses a and b.
    switch (st[0])
    {
    case 'a':
        st.remove_prefix(1);
        if (result == LuminosityClass::Ib)
        {
            if (st.starts_with("-0"sv))
            {
                st.remove_prefix(2);
                return LuminosityClass::Ia0;
            }
            else if (st.starts_with('0'))
            {
                st.remove_prefix(1);
                return LuminosityClass::Ia0;
            }

            return LuminosityClass::Ia;
        }

        return result;

    case 'b':
        st.remove_prefix(1);
        return result;

    case '-':
        if (allowCompatibilityNames && result == LuminosityClass::Ib)
        {
            // Support original Celestia spellings I-a, I-a0, I-b
            constexpr std::array compatibilityNames
            {
                std::make_pair("-a0"sv, LuminosityClass::Ia0),
                std::make_pair("-a"sv, LuminosityClass::Ia),
                std::make_pair("-b"sv, LuminosityClass::Ib),
            };

            static_assert(std::ranges::is_sorted(compatibilityNames, std::ranges::greater{}, [](const auto& c) { return c.first.size(); }));

            auto it = std::ranges::find_if(compatibilityNames, [&st](const auto& c) { return st.starts_with(c.first); });
            if (it != compatibilityNames.end())
            {
                st.remove_prefix(it->first.size());
                return it->second;
            }
        }
        [[fallthrough]];

    default:
        return result;
    }
}

// The following code implements a parser for spectral types. It is a very
// forgiving parser, returning unknown for any of the spectral type fields
// it can't find, and silently ignoring any extra characters in the spectral
// type.  The parser is written this way because the spectral type strings
// from the Hipparcos catalog are quite irregular.
StellarClass
StellarClass::parse(std::string_view st)
{
    if (st.empty())
        return {};

    auto luminosityClass = parseLuminosityPrefix(st);
    auto spectralClass = parseSpectralClass(st, luminosityClass != LuminosityClass::Unknown);
    if (spectralClass < SpectralClass::_FirstNormal || spectralClass >= SpectralClass::_FirstExotic)
        return StellarClass(spectralClass);

    auto subClass = parseSubclass(st, true);
    if (luminosityClass != LuminosityClass::Unknown)
        return StellarClass(spectralClass, subClass, luminosityClass);

    if (auto pos = st.find_first_not_of(' '); pos == std::string_view::npos)
        return StellarClass(spectralClass, subClass);
    else
        st.remove_prefix(pos);

    luminosityClass = parseLuminosityClass(st, true);
    return StellarClass(spectralClass, subClass, luminosityClass);
}

} // end namespace celestia::engine

fmt::format_context::iterator
fmt::formatter<celestia::engine::StellarClass>::format(const celestia::engine::StellarClass& stellarClass,
                                                       fmt::format_context& ctx) const
{
    using namespace celestia::engine;
    auto result = ctx.out();

    auto spectralClass = stellarClass.getSpectralClass();
    assert(spectralClass < SpectralClass::_Count);
    if (m_display)
    {
        switch (spectralClass)
        {
        case SpectralClass::NeutronStar: return fmt::format_to(result, "{}", _("Neutron star"));
        case SpectralClass::BlackHole: return fmt::format_to(result, "{}", _("Black hole"));
        case SpectralClass::Barycenter: return fmt::format_to(result, "{}", _("Barycenter"));
        default: break;
        }
    }

    constexpr std::array spectralTypeStrings
    {
        "?"sv,
        "O"sv,
        "B"sv,
        "A"sv,
        "F"sv,
        "G"sv,
        "K"sv,
        "M"sv,
        "L"sv,
        "T"sv,
        "Y"sv,
        "S"sv,
        "C"sv,
        "R"sv,
        "N"sv,
        "WO"sv,
        "WC"sv,
        "WN"sv,
        "D"sv,
        "DA"sv,
        "DB"sv,
        "DC"sv,
        "DO"sv,
        "DQ"sv,
        "DX"sv,
        "DZ"sv,
        "Q"sv,
        "X"sv,
        "Bary"sv,
        "?"sv, // _Count
    };

    auto luminosityClass = stellarClass.getLuminosityClass();
    assert(luminosityClass < LuminosityClass::_Count);

    // Hot subdwarfs are prefixed with "sd", while cool subdwarfs use
    // luminosity class VI, per recommendations in arXiv:0805.2567v1
    bool hasLuminosityPrefix = false;
    if (luminosityClass == LuminosityClass::VI &&
        spectralClass >= SpectralClass::O && spectralClass <= SpectralClass::A)
    {
        result = fmt::format_to(result, "sd"sv);
        hasLuminosityPrefix = true;
    }

    result = fmt::format_to(result, "{}", spectralTypeStrings[static_cast<std::size_t>(spectralClass)]);

    if (auto subclass = stellarClass.getSubclass(); subclass < SpectralSubclass::Unknown)
        result = fmt::format_to(result, "{}", static_cast<int>(subclass));

    if (!hasLuminosityPrefix)
    {
        constexpr std::array luminosityStrings
        {
            "Ia0"sv,
            "Ia"sv,
            "Ib"sv,
            "II"sv,
            "III"sv,
            "IV"sv,
            "V"sv,
            "VI"sv,
            ""sv,
            ""sv, // _Count
        };

        result = fmt::format_to(result, "{}", luminosityStrings[static_cast<std::size_t>(luminosityClass)]);
    }

    return result;
}
