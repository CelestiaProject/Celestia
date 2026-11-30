// starbrowser.cpp
//
// Copyright (C) 2023, The Celestia Development Team
//
// Original version:
// Copyright (C) 2001, Chris Laurel <claurel@shatters.net>
// Incorporates elements from qtcelestialbrowser.cpp
// Copyright (C) 2007-2008, Celestia Development Team
//
// Star browser tool for Celestia.
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "starbrowser.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <compare>
#include <numbers>
#include <utility>

#include "star.h"
#include "stardb.h"
#include "univcoord.h"
#include "universe.h"

using namespace std::string_view_literals;

namespace celestia::engine
{

namespace
{

inline float
distanceSquared(const Star& star,
                double jd,
                const Eigen::Vector3f& pos,
                const UniversalCoord& ucPos)
{
    // For the purposes of building the list, we can use the squared distance
    // to avoid evaluating unnecessary square roots.
    float distance = (pos - star.getPosition()).squaredNorm();

    // If the stars are closer than one light year, use
    // a more precise distance estimate.
    if (distance < 1.0f)
        distance = static_cast<float>((ucPos - star.getPosition(jd)).toLy().squaredNorm());

    return distance;
}

bool
parentHasPlanets(const SolarSystemCatalog* solarSystems, const Star* star)
{
    // When searching for visible stars only, also take planets orbiting the
    // parent barycenters into account
    const auto end = solarSystems->end();
    for (;;)
    {
        star = star->getOrbitBarycenter();
        if (star == nullptr || star->getVisibility())
            return false;

        if (solarSystems->find(star->getIndex()) != end)
            return true;
    }
}

template<typename PROCESSOR>
void processOctree(const StarOctree& octree,
                   std::vector<StarBrowserRecord>& records,
                   std::uint32_t size,
                   const StarBrowser& browser)
{
    records.clear();
    records.reserve(size);

    PROCESSOR processor(records, size, browser);
    octree.processBreadthFirst(processor);
    processor.finalize();
}

constexpr bool
isComparableAcrossTypes(SpectralClass sc)
{
    return SpectralClass::O <= sc && sc <= SpectralClass::Y;
}

constexpr bool
isAllowedForRanges(SpectralClass sc)
{
    return SpectralClass::_FirstNormal <= sc && sc < SpectralClass::_FirstExotic;
}

constexpr bool
isValidSpectralClassRange(SpectralClass sc1, SpectralClass sc2)
{
    return sc1 == sc2 || (isComparableAcrossTypes(sc1) && isComparableAcrossTypes(sc2));
}

constexpr std::partial_ordering
compareSpectralClass(SpectralClass lhs, SpectralClass rhs)
{
    // Asymmetric comparison, allow the D white dwarf type to act as a wildcard
    if (lhs == rhs ||
        (rhs == SpectralClass::D && lhs >= SpectralClass::_FirstWhiteDwarf && lhs < SpectralClass::_FirstExotic))
    {
        return std::partial_ordering::equivalent;
    }

    return isComparableAcrossTypes(lhs) && isComparableAcrossTypes(rhs)
        ? lhs <=> rhs
        : std::partial_ordering::unordered;
}

constexpr std::partial_ordering
compareSpectralSubclass(SpectralSubclass lhs, SpectralSubclass rhs)
{
    if (lhs == rhs)
        return std::partial_ordering::equivalent;

    return lhs == SpectralSubclass::Unknown || rhs == SpectralSubclass::Unknown
        ? std::partial_ordering::unordered
        : lhs <=> rhs;
}

constexpr std::partial_ordering
compareSpectra(SpectralClass lhsClass, SpectralSubclass lhsSubclass,
               SpectralClass rhsClass, SpectralSubclass rhsSubclass)
{
    // Asymmetric comparison, if the RHS subclass is unknown, we only
    // check the class. This supports e.g. matching M3 with a range of
    // G5-M
    if (auto cmp = compareSpectralClass(lhsClass, rhsClass);
        rhsSubclass == SpectralSubclass::Unknown || !std::is_eq(cmp))
    {
        return cmp;
    }

    return compareSpectralSubclass(lhsSubclass, rhsSubclass);
}


void trimWhitespace(std::string_view& st)
{
    constexpr auto whitespace = "\t "sv;
    auto pos = st.find_first_not_of(whitespace);
    if (pos == std::string_view::npos)
    {
        st = {};
        return;
    }

    st.remove_prefix(pos);
    pos = st.find_last_not_of(whitespace);
    assert(pos != std::string_view::npos);
    st = st.substr(0, pos + 1);
}

} // end unnamed namespace

class SpectralTypeFilter::Parser
{
public:
    explicit Parser(Filter& filter) : m_filter(filter) {}
    bool parseFilter(std::string_view);

private:
    Operation parseOperation(std::string_view&);
    bool parseSpectralTypeFilter(std::string_view&);
    bool parseLuminosityFilter(std::string_view&);

    Filter& m_filter;
    Operation m_operation{ Operation::None };
};

SpectralTypeFilter::Operation
SpectralTypeFilter::Parser::parseOperation(std::string_view& st)
{
    constexpr std::array operations
    {
        std::make_pair("<="sv, Operation::LessEqual),
        std::make_pair(">="sv, Operation::GreaterEqual),
        std::make_pair("<"sv, Operation::Less),
        std::make_pair(">"sv, Operation::Greater),
    };

    static_assert(std::ranges::is_sorted(operations, std::ranges::greater{}, [](const auto& op) { return op.first.size(); }));

    if (auto it = std::ranges::find_if(operations, [&st](const auto& op) { return st.starts_with(op.first); });
        it == operations.end())
    {
        m_operation = Operation::None;
    }
    else
    {
        st.remove_prefix(it->first.size());
        m_operation = it->second;
    }

    return m_operation;
}

bool
SpectralTypeFilter::Parser::parseSpectralTypeFilter(std::string_view& st)
{
    using std::swap;

    auto operation = parseOperation(st);
    bool hasLuminosityPrefix = false;
    m_filter.luminosityFilter.first = StellarClass::parseLuminosityPrefix(st);
    if (m_filter.luminosityFilter.first != LuminosityClass::Unknown)
    {
        hasLuminosityPrefix = true;
        m_filter.luminosityFilter.operation = Operation::Equal;
    }

    m_filter.spectralFilter.firstClass = StellarClass::parseSpectralClass(st, hasLuminosityPrefix);
    if (m_filter.spectralFilter.firstClass == SpectralClass::Unknown)
        return true;

    // force luminosity filter to re-parse operation
    m_operation = Operation::None;

    m_filter.spectralFilter.firstSubclass = StellarClass::parseSubclass(st, false);
    if (operation != Operation::None || !st.starts_with('-'))
    {
        m_filter.spectralFilter.operation = operation == Operation::None ? Operation::Equal : operation;
        return true;
    }

    m_filter.spectralFilter.operation = Operation::Range;
    st.remove_prefix(1);

    if (m_filter.spectralFilter.firstSubclass != SpectralSubclass::Unknown)
    {
        m_filter.spectralFilter.secondSubclass = StellarClass::parseSubclass(st, false);
        if (m_filter.spectralFilter.secondSubclass != SpectralSubclass::Unknown)
        {
            m_filter.spectralFilter.secondClass = m_filter.spectralFilter.firstClass;
            if (m_filter.spectralFilter.secondSubclass < m_filter.spectralFilter.firstSubclass)
                swap(m_filter.spectralFilter.firstSubclass, m_filter.spectralFilter.secondSubclass);
            return true;
        }
    }

    if (!isAllowedForRanges(m_filter.spectralFilter.firstClass))
        return false;

    if (hasLuminosityPrefix)
    {
        // Handle ranges like sdO-sdB = sdO-B. Luminosity prefixes must match, e.g. sdB-dM is invalid
        auto secondPrefix = StellarClass::parseLuminosityPrefix(st);
        if (secondPrefix != LuminosityClass::Unknown && secondPrefix != m_filter.luminosityFilter.first)
            return false;
    }

    m_filter.spectralFilter.secondClass = StellarClass::parseSpectralClass(st, hasLuminosityPrefix);
    if (!isAllowedForRanges(m_filter.spectralFilter.secondClass) ||
        !isValidSpectralClassRange(m_filter.spectralFilter.firstClass,
                                   m_filter.spectralFilter.secondClass))
    {
        return false;
    }

    m_filter.spectralFilter.secondSubclass = StellarClass::parseSubclass(st, false);
    if (m_filter.spectralFilter.secondClass < m_filter.spectralFilter.firstClass)
    {
        swap(m_filter.spectralFilter.firstClass, m_filter.spectralFilter.secondClass);
        swap(m_filter.spectralFilter.firstSubclass, m_filter.spectralFilter.secondSubclass);
    }
    else if (m_filter.spectralFilter.firstClass == m_filter.spectralFilter.secondClass &&
             std::is_gt(compareSpectralSubclass(m_filter.spectralFilter.firstSubclass,
                                                m_filter.spectralFilter.secondSubclass)))
    {
        swap(m_filter.spectralFilter.firstSubclass, m_filter.spectralFilter.secondSubclass);
    }

    return true;
}

bool
SpectralTypeFilter::Parser::parseLuminosityFilter(std::string_view& st)
{
    using std::swap;

    if (m_operation == Operation::None)
        parseOperation(st);

    m_filter.luminosityFilter.first = StellarClass::parseLuminosityClass(st, false);
    if (m_filter.luminosityFilter.first == LuminosityClass::Unknown)
    {
        return m_operation == Operation::None;
    }
    else if (m_operation != Operation::None || !st.starts_with('-'))
    {
        m_filter.luminosityFilter.operation = m_operation == Operation::None ? Operation::Equal : m_operation;
        return true;
    }

    m_filter.luminosityFilter.operation = Operation::Range;
    st.remove_prefix(1);

    m_filter.luminosityFilter.second = StellarClass::parseLuminosityClass(st, false);
    if (m_filter.luminosityFilter.second == LuminosityClass::Unknown)
        return false;

    if (m_filter.luminosityFilter.second < m_filter.luminosityFilter.first)
        swap(m_filter.luminosityFilter.first, m_filter.luminosityFilter.second);

    return true;
}

bool
SpectralTypeFilter::Parser::parseFilter(std::string_view st)
{
    m_filter.spectralFilter.operation = Operation::None;
    m_filter.luminosityFilter.operation = Operation::None;

    if (!parseSpectralTypeFilter(st))
        return false;

    trimWhitespace(st);

    // If we have luminosity prefixes, don't try parsing the luminosity filter
    if (m_filter.luminosityFilter.operation != Operation::None)
        return st.empty();

    return parseLuminosityFilter(st) && st.empty();
}

bool
SpectralTypeFilter::SpectralFilter::filter(SpectralClass spectralClass,
                                           SpectralSubclass subclass) const
{
    if (operation == Operation::None)
        return true;

    const auto cmp = compareSpectra(spectralClass, subclass, firstClass, firstSubclass);
    switch (operation)
    {
    case Operation::Equal: return std::is_eq(cmp);
    case Operation::Less: return std::is_lt(cmp);
    case Operation::LessEqual: return std::is_lteq(cmp);
    case Operation::Greater: return std::is_gt(cmp);
    case Operation::GreaterEqual: return std::is_gteq(cmp);

    case Operation::Range:
        return std::is_gteq(cmp) &&
               std::is_lteq(compareSpectra(spectralClass, subclass, secondClass, secondSubclass));

    default:
        assert(0);
        return false;
    }
}

bool
SpectralTypeFilter::LuminosityFilter::filter(LuminosityClass luminosityClass) const
{
    if (operation == Operation::None)
        return true;

    if (operation == Operation::Equal)
        return luminosityClass == first;

    if (luminosityClass == LuminosityClass::Unknown)
        return false;

    switch (operation)
    {
    case Operation::Less: return luminosityClass < first;
    case Operation::LessEqual: return luminosityClass <= first;
    case Operation::Greater: return luminosityClass > first;
    case Operation::GreaterEqual: return luminosityClass >= first;
    case Operation::Range: return luminosityClass >= first && luminosityClass <= second;
    default: assert(0); return false;
    }
}

bool
SpectralTypeFilter::Filter::filter(StellarClass sc) const
{
    return spectralFilter.filter(sc.getSpectralClass(), sc.getSubclass())
        && luminosityFilter.filter(sc.getLuminosityClass());
}

bool
SpectralTypeFilter::filter(const Star& star) const
{
    if (m_filters.empty())
        return true;

    auto spectralType = star.getSpectralType();
    return std::ranges::any_of(m_filters, [spectralType](const auto& f) { return f.filter(spectralType); });
}

bool
SpectralTypeFilter::parse(std::string_view st)
{
    m_filters.clear();
    trimWhitespace(st);
    while (!st.empty())
    {
        if (m_filters.size() == decltype(m_filters)::capacity())
            return false;

        auto pos = st.find(',');
        auto section = st.substr(0, pos);
        trimWhitespace(section);
        if (!section.empty())
        {
            Filter& filter = m_filters.emplace_back();
            Parser parser(filter);
            if (!parser.parseFilter(section))
            {
                m_filters.pop_back();
                return false;
            }
        }

        if (pos == std::string_view::npos)
            break;

        st = st.substr(pos + 1);
    }

    return true;
}

class StarBrowser::DistanceProcessor
{
public:
    DistanceProcessor(std::vector<StarBrowserRecord>&,
                      std::uint32_t,
                      const StarBrowser&);

    ~DistanceProcessor() = default;

    DistanceProcessor(const DistanceProcessor&) = delete;
    DistanceProcessor& operator=(const DistanceProcessor&) = delete;
    DistanceProcessor(DistanceProcessor&&) noexcept = default;
    DistanceProcessor& operator=(DistanceProcessor&&) noexcept = default;

    bool checkNode(const Eigen::Vector3f&, float, float) const;
    void process(const Star&);
    void finalize();

private:
    static float getSortKey(const StarBrowserRecord& r) { return r.distance; }

    const StarBrowser* m_browser;
    std::vector<StarBrowserRecord>* m_records;
    Eigen::Vector3f m_pos;
    std::uint32_t m_size;
    float m_maxDistance{ std::numeric_limits<float>::max() };
};

StarBrowser::DistanceProcessor::DistanceProcessor(std::vector<StarBrowserRecord>& records,
                                                  std::uint32_t size,
                                                  const StarBrowser& browser) :
    m_browser(&browser),
    m_records(&records),
    m_pos(browser.m_ucPos.toLy().cast<float>()),
    m_size(size)
{
    assert(m_size > 0);
}

bool
StarBrowser::DistanceProcessor::checkNode(const Eigen::Vector3f& center,
                                          float size,
                                          float /* brightestMag */) const
{
    if (m_records->size() < m_size)
        return true;

    // Compute the distance to node; this is equal to the distance to
    // the cellCenterPos of the node minus the boundingRadius of the node, scale * SQRT3.
    float nodeDistance = (m_pos - center).norm() - size * std::numbers::sqrt3_v<float>;
    return nodeDistance <= m_maxDistance;
}

void
StarBrowser::DistanceProcessor::process(const Star& star)
{
    if (!m_browser->filterStar(star))
        return;

    const Star* oldWorst = m_records->empty() ? nullptr : m_records->front().star;
    auto distance2 = distanceSquared(star, m_browser->m_jd, m_pos, m_browser->m_ucPos);
    if (m_records->size() < m_size)
    {
        auto& record = m_records->emplace_back(&star);
        record.distance = distance2;
        std::ranges::push_heap(*m_records, {}, &getSortKey);
    }
    else if (distance2 < m_records->front().distance)
    {
        std::ranges::pop_heap(*m_records, {}, &getSortKey);
        auto& record = m_records->back();
        record.star = &star;
        record.distance = distance2;
        std::ranges::push_heap(*m_records, {}, &getSortKey);
    }
    else
    {
        return;
    }

    if (m_records->front().star != oldWorst)
        m_maxDistance = std::sqrt(m_records->front().distance);
}

void
StarBrowser::DistanceProcessor::finalize()
{
    std::ranges::sort_heap(*m_records, {}, &getSortKey);
    for (StarBrowserRecord& record : *m_records)
    {
        record.distance = std::sqrt(record.distance);
        record.appMag = record.star->getApparentMagnitude(record.distance);
    }
}

class StarBrowser::AppMagProcessor
{
public:
    AppMagProcessor(std::vector<StarBrowserRecord>&,
                    std::uint32_t,
                    const StarBrowser&);

    ~AppMagProcessor() = default;

    AppMagProcessor(const AppMagProcessor&) = delete;
    AppMagProcessor& operator=(const AppMagProcessor&) = delete;
    AppMagProcessor(AppMagProcessor&&) noexcept = default;
    AppMagProcessor& operator=(AppMagProcessor&&) noexcept = default;

    bool checkNode(const Eigen::Vector3f&, float, float) const;
    void process(const Star&);
    void finalize();

private:
    static float getSortKey(const StarBrowserRecord& r) { return r.appMag; }

    const StarBrowser* m_browser;
    std::vector<StarBrowserRecord>* m_records;
    Eigen::Vector3f m_pos;
    std::uint32_t m_size;
};

StarBrowser::AppMagProcessor::AppMagProcessor(std::vector<StarBrowserRecord>& records,
                                              std::uint32_t size,
                                              const StarBrowser& browser) :
    m_browser(&browser),
    m_records(&records),
    m_pos(browser.m_ucPos.toLy().cast<float>()),
    m_size(size)
{
    assert(m_size > 0);
}

bool
StarBrowser::AppMagProcessor::checkNode(const Eigen::Vector3f& center,
                                        float size,
                                        float brightestMag) const
{
    if (m_records->size() < m_size)
        return true;

    // Compute the distance to node; this is equal to the distance to
    // the cellCenterPos of the node minus the boundingRadius of the node, scale * SQRT3.
    float nodeDistance = (m_pos - center).norm() - size * std::numbers::sqrt3_v<float>;
    if (nodeDistance < 1e-3f)
        return true;

    float nodeAppMag = astro::absToAppMag(brightestMag, nodeDistance);
    return nodeAppMag < m_records->front().appMag;
}

void
StarBrowser::AppMagProcessor::process(const Star& star)
{
    if (!m_browser->filterStar(star))
        return;

    auto distance = std::sqrt(distanceSquared(star, m_browser->m_jd, m_pos, m_browser->m_ucPos));
    auto appMag = star.getApparentMagnitude(distance);
    if (m_records->size() < m_size)
    {
        auto& record = m_records->emplace_back(&star);
        record.distance = distance;
        record.appMag = appMag;
        std::ranges::push_heap(*m_records, {}, &getSortKey);
    }
    else if (appMag < m_records->front().appMag)
    {
        std::ranges::pop_heap(*m_records, {}, &getSortKey);
        auto& record = m_records->back();
        record.star = &star;
        record.distance = distance;
        record.appMag = appMag;
        std::ranges::push_heap(*m_records, {}, &getSortKey);
    }
}

void
StarBrowser::AppMagProcessor::finalize()
{
    std::ranges::sort_heap(*m_records, {}, &getSortKey);
}

class StarBrowser::AbsMagProcessor
{
public:
    AbsMagProcessor(std::vector<StarBrowserRecord>&,
                    std::uint32_t,
                    const StarBrowser&);

    ~AbsMagProcessor() = default;

    AbsMagProcessor(const AbsMagProcessor&) = delete;
    AbsMagProcessor& operator=(const AbsMagProcessor&) = delete;
    AbsMagProcessor(AbsMagProcessor&&) noexcept = default;
    AbsMagProcessor& operator=(AbsMagProcessor&&) noexcept = default;

    bool checkNode(const Eigen::Vector3f&, float, float) const;
    void process(const Star&);
    void finalize();

private:
    static float getSortKey(const StarBrowserRecord& r) { return r.star->getAbsoluteMagnitude(); }

    const StarBrowser* m_browser;
    std::vector<StarBrowserRecord>* m_records;
    Eigen::Vector3f m_pos;
    std::uint32_t m_size;
};

StarBrowser::AbsMagProcessor::AbsMagProcessor(std::vector<StarBrowserRecord>& records,
                                              std::uint32_t size,
                                              const StarBrowser& browser) :
    m_browser(&browser),
    m_records(&records),
    m_pos(browser.m_ucPos.toLy().cast<float>()),
    m_size(size)
{
    assert(m_size > 0);
}

bool
StarBrowser::AbsMagProcessor::checkNode(const Eigen::Vector3f& /* center */,
                                        float /* size */,
                                        float brightestMag) const
{
    if (m_records->size() < m_size)
        return true;

    return brightestMag < m_records->front().star->getAbsoluteMagnitude();
}

void
StarBrowser::AbsMagProcessor::process(const Star& star)
{
    if (!m_browser->filterStar(star))
        return;

    if (m_records->size() < m_size)
    {
        m_records->emplace_back(&star);
        std::ranges::push_heap(*m_records, {}, &getSortKey);
    }
    else if (star.getAbsoluteMagnitude() < m_records->front().star->getAbsoluteMagnitude())
    {
        std::ranges::pop_heap(*m_records, {}, &getSortKey);
        m_records->back().star = &star;
        std::ranges::push_heap(*m_records, {}, &getSortKey);
    }
}

void
StarBrowser::AbsMagProcessor::finalize()
{
    std::ranges::sort_heap(*m_records, {}, &getSortKey);
    for (StarBrowserRecord& record : *m_records)
    {
        record.distance = std::sqrt(distanceSquared(*record.star, m_browser->m_jd, m_pos, m_browser->m_ucPos));
        record.appMag = record.star->getApparentMagnitude(record.distance);
    }
}

StarBrowser::StarBrowser(const Universe* universe,
                         std::uint32_t size,
                         Comparison comparison,
                         Filter filter) :
    m_starCatalog(universe->getStarCatalog()),
    m_solarSystemCatalog(universe->getSolarSystemCatalog()),
    m_size(size),
    m_comparison(comparison),
    m_filter(filter)
{
    if (m_size < MinListStars)
        m_size = MinListStars;
    else if (m_size > MaxListStars)
        m_size = MaxListStars;
}

bool
StarBrowser::setSize(std::uint32_t size)
{
    m_size = size;
    if (m_size < MinListStars)
    {
        m_size = MinListStars;
        return false;
    }
    if (m_size > MaxListStars)
    {
        m_size = MaxListStars;
        return false;
    }
    return true;
}

void
StarBrowser::setPosition(const UniversalCoord& ucPos)
{
    m_ucPos = ucPos;
}

bool
StarBrowser::filterStar(const Star& star) const
{
    // If ordering is done by brightness, filter out barycenters by default
    bool visibleOnly = util::is_set(m_filter, StarBrowser::Filter::Visible);
    if (visibleOnly && !star.getVisibility())
        return false;

    if (util::is_set(m_filter, StarBrowser::Filter::Multiple))
    {
        auto barycenter = star.getOrbitBarycenter();

        // Check the number of stars orbiting the barycenter to handle cases
        // like the Sun orbiting the Solar System Barycenter
        if (barycenter == nullptr || barycenter->getOrbitingStars().size() < 2)
            return false;
    }

    if (util::is_set(m_filter, StarBrowser::Filter::WithPlanets))
    {
        if (!m_solarSystemCatalog)
            return false;

        auto it = m_solarSystemCatalog->find(star.getIndex());
        if (it == m_solarSystemCatalog->end() &&
            !(visibleOnly && parentHasPlanets(m_solarSystemCatalog, &star)))
        {
            return false;
        }
    }

    return !util::is_set(m_filter, StarBrowser::Filter::SpectralType)
        || m_spectralTypeFilter.filter(star);
}

void
StarBrowser::populate(std::vector<StarBrowserRecord>& records) const
{
    records.clear();
    if (!m_starCatalog)
        return;

    const StarOctree* octree = m_starCatalog->getOctree();
    if (!octree)
        return;

    switch (m_comparison)
    {
    case Comparison::Nearest:
        processOctree<DistanceProcessor>(*octree, records, m_size, *this);
        break;

    case Comparison::ApparentMagnitude:
        processOctree<AppMagProcessor>(*octree, records, m_size, *this);
        break;

    case Comparison::AbsoluteMagnitude:
        processOctree<AbsMagProcessor>(*octree, records, m_size, *this);
        break;

    default:
        assert(0);
        return;
    }
}

} // end namespace celestia::engine
