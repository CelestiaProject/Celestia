// customorbit_test.cpp
//
// Copyright (C) 2026-present, the Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

#include <Eigen/Core>
#include <doctest.h>

#include <celephem/customorbit.h>
#include <celephem/orbit.h>
#include <celmath/mathlib.h>

using namespace std::string_view_literals;

namespace ephem = celestia::ephem;
namespace math = celestia::math;

namespace
{

struct MoonDirection
{
    std::string_view name;
    double tdb;
    std::array<double, 3> direction;
};

// Directions from Jupiter computed with Astronomy Engine 2.1
// (https://github.com/cosinekitty/astronomy), which uses the L1.2 theory,
// rotated into Celestia's fixed (J2000) frame of Jupiter's equator.
// The first date is 13 January 1610, 18:00.
constexpr std::array galileanMoons
{
    MoonDirection{ "io"sv, 2309113.25, { 0.99166, -0.00070, 0.12892 } },
    MoonDirection{ "europa"sv, 2309113.25, { -0.72234, -0.00434, -0.69153 } },
    MoonDirection{ "ganymede"sv, 2309113.25, { 0.45790, -0.00154, 0.88900 } },
    MoonDirection{ "callisto"sv, 2309113.25, { 0.43465, 0.01020, 0.90054 } },
    MoonDirection{ "io"sv, 2415020.50, { -0.03696, -0.00011, 0.99932 } },
    MoonDirection{ "europa"sv, 2415020.50, { -0.99183, -0.00467, -0.12751 } },
    MoonDirection{ "ganymede"sv, 2415020.50, { -0.80238, -0.00077, 0.59682 } },
    MoonDirection{ "callisto"sv, 2415020.50, { -0.03014, 0.00427, 0.99954 } },
    MoonDirection{ "io"sv, 2451545.00, { 0.76471, 0.00038, -0.64437 } },
    MoonDirection{ "europa"sv, 2451545.00, { -0.57945, 0.00452, 0.81500 } },
    MoonDirection{ "ganymede"sv, 2451545.00, { -0.46876, 0.00195, 0.88332 } },
    MoonDirection{ "callisto"sv, 2451545.00, { -0.21171, -0.00333, -0.97733 } },
    MoonDirection{ "io"sv, 2461400.50, { 0.82557, -0.00047, 0.56430 } },
    MoonDirection{ "europa"sv, 2461400.50, { 0.89633, 0.00785, 0.44333 } },
    MoonDirection{ "ganymede"sv, 2461400.50, { 0.38076, 0.00153, -0.92467 } },
    MoonDirection{ "callisto"sv, 2461400.50, { 0.41063, 0.00441, 0.91179 } },
    MoonDirection{ "io"sv, 2506331.50, { 0.98916, 0.00024, -0.14686 } },
    MoonDirection{ "europa"sv, 2506331.50, { -0.53374, -0.00795, -0.84561 } },
    MoonDirection{ "ganymede"sv, 2506331.50, { 0.03738, 0.00015, -0.99930 } },
    MoonDirection{ "callisto"sv, 2506331.50, { 0.91276, -0.00304, -0.40848 } },
};

} // end unnamed namespace

TEST_SUITE_BEGIN("Custom orbits");

TEST_CASE("Galilean moons stay in the J2000 frame far from J2000")
{
    for (const auto& [name, tdb, direction] : galileanMoons)
    {
        CAPTURE(name);
        CAPTURE(tdb);

        auto orbit = ephem::GetCustomOrbit(name);
        REQUIRE(orbit != nullptr);

        Eigen::Vector3d actual = orbit->positionAtTime(tdb).normalized();
        Eigen::Vector3d expected(direction[0], direction[1], direction[2]);
        double error = math::radToDeg(std::acos(std::min(actual.dot(expected.normalized()), 1.0)));
        CHECK(error < 0.3);
    }
}

TEST_SUITE_END();
