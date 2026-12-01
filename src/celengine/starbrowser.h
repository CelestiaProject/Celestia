// starbrowser.h
//
// Copyright (C) 2023, The Celestia Development Team
//
// Original version:
// Copyright (C) 2001, Chris Laurel <claurel@shatters.net>
// Incorporates elements from qtcelestialbrowser.cpp
// Copyright (C) 2007-2008, Celestia Development Team
//
// Star browser tool for celestia.
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#pragma once

#include <any>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>
#include <vector>

#include <boost/container/static_vector.hpp>
#include <Eigen/Core>

#include <celastro/date.h>
#include <celutil/flag.h>
#include "solarsys.h"
#include "stellarclass.h"
#include "univcoord.h"

class Star;
class StarDatabase;
class Universe;

namespace celestia::engine
{

struct StarBrowserRecord
{
    explicit StarBrowserRecord(const Star* _star) : star(_star) {}
    const Star* star;
    float distance{ std::numeric_limits<float>::max() };
    float appMag{ std::numeric_limits<float>::max() };
    std::any userData;
};

class SpectralTypeFilter
{
public:
    bool filter(const Star&) const;
    bool parse(std::string_view);

private:
    static constexpr std::size_t MaxFilters = 8;

    struct Parser;

    enum class Operation : std::uint8_t
    {
        None,
        Equal,
        Less,
        LessEqual,
        Greater,
        GreaterEqual,
        Range,
    };

    struct SpectralFilter
    {
        bool filter(SpectralClass, SpectralSubclass) const;

        Operation operation{ Operation::None };
        SpectralClass firstClass{ SpectralClass::Unknown };
        SpectralSubclass firstSubclass{ SpectralSubclass::Unknown };
        SpectralClass secondClass{ SpectralClass::Unknown };
        SpectralSubclass secondSubclass{ SpectralSubclass::Unknown };
    };

    struct LuminosityFilter
    {
        bool filter(LuminosityClass) const;

        Operation operation{ Operation::None };
        LuminosityClass first{ LuminosityClass::Unknown };
        LuminosityClass second{ LuminosityClass::Unknown };
    };

    struct Filter
    {
        bool filter(StellarClass) const;

        SpectralFilter spectralFilter;
        LuminosityFilter luminosityFilter;
    };

    boost::container::static_vector<Filter, MaxFilters> m_filters;
};

class StarBrowser
{
public:
    static constexpr std::uint32_t MinListStars = 10;
    static constexpr std::uint32_t DefaultListStars = 100;
    static constexpr std::uint32_t MaxListStars = 1000;

    static_assert(MinListStars <= DefaultListStars);
    static_assert(DefaultListStars <= MaxListStars);

    enum class Comparison : int
    {
        Nearest,
        ApparentMagnitude,
        AbsoluteMagnitude,
    };

    enum class Filter : unsigned int
    {
        All          = 0,
        Visible      = 0x1,
        Multiple     = 0x2,
        WithPlanets  = 0x4,
        SpectralType = 0x8,
    };

    explicit StarBrowser(const Universe*,
                         std::uint32_t = DefaultListStars,
                         Comparison = Comparison::Nearest,
                         Filter = Filter::Visible);

    inline Comparison comparison() const noexcept { return m_comparison; }
    inline void setComparison(Comparison newComparison) { m_comparison = newComparison; }

    inline Filter filter() const noexcept { return m_filter; }
    inline void setFilter(Filter newFilter) { m_filter = newFilter; }

    inline std::uint32_t size() const noexcept { return m_size; }
    bool setSize(std::uint32_t newSize);

    void setSpectralTypeFilter(const SpectralTypeFilter& f) { m_spectralTypeFilter = f; }

    const UniversalCoord& position() const noexcept { return m_ucPos; }
    void setPosition(const UniversalCoord&);
    double time() const noexcept { return m_jd; }
    inline void setTime(double jd) { m_jd = jd; }

    void populate(std::vector<StarBrowserRecord>&) const;

private:
    class AbsMagProcessor;
    class AppMagProcessor;
    class DistanceProcessor;

    bool filterStar(const Star&) const;

    const StarDatabase* m_starCatalog;
    const SolarSystemCatalog* m_solarSystemCatalog;

    // The star browser data is valid for a particular point
    // in space/time, and for performance issues is not continuously
    // updated.
    UniversalCoord m_ucPos;
    double m_jd{ celestia::astro::J2000 };

    std::uint32_t m_size;

    Comparison m_comparison;
    Filter m_filter;

    SpectralTypeFilter m_spectralTypeFilter;
};

ENUM_CLASS_BITWISE_OPS(StarBrowser::Filter);

} // end namespace celestia::engine
