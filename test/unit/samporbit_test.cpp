// Copyright (C) 2026-present, the Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include <doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string_view>
#include <vector>

#include <Eigen/Core>

#include <celephem/orbit.h>
#include <celephem/samporbit.h>

namespace ephem = celestia::ephem;

namespace
{

constexpr double StartTime = 2451545.0;
constexpr double Side = 1000.0;
// Julian dates near J2000 resolve about 4e-10 days, or 4e-7 km along a side
constexpr double Tolerance = Side * 1.0e-6;

// Records the samples as the orbit plotter sees them: a sample repeated at the
// same time keeps the first velocity as the one arriving at the point and the
// second as the one leaving it.
class PlotSampleRecorder : public ephem::OrbitSampleProc
{
public:
    struct Sample
    {
        double t;
        Eigen::Vector3d position;
        Eigen::Vector3d velocityIn;
        Eigen::Vector3d velocityOut;
    };

    void sample(double t, const Eigen::Vector3d& position, const Eigen::Vector3d& velocity) override
    {
        if (!samples.empty() && t == samples.back().t)
            samples.back().velocityOut = velocity;
        else
            samples.push_back({ t, position, velocity, velocity });
    }

    std::vector<Sample> samples;
};

// Largest distance between the cubic Hermite segments drawn from the samples
// and the position the orbit reports at the same time.
double
maxPlotError(const ephem::Orbit& orbit)
{
    PlotSampleRecorder recorder;
    double start = 0.0;
    double end = 0.0;
    orbit.getValidRange(start, end);
    orbit.sample(start, end, recorder);

    const auto& samples = recorder.samples;
    REQUIRE(samples.size() > 1);

    double maxError = 0.0;
    for (std::size_t i = 1; i < samples.size(); ++i)
    {
        const auto& s0 = samples[i - 1];
        const auto& s1 = samples[i];
        double dt = s1.t - s0.t;
        for (int k = 1; k < 20; ++k)
        {
            double s = k / 20.0;
            double s2 = s * s;
            double s3 = s2 * s;
            Eigen::Vector3d plotted = (2.0 * s3 - 3.0 * s2 + 1.0) * s0.position +
                                      (s3 - 2.0 * s2 + s) * dt * s0.velocityOut +
                                      (-2.0 * s3 + 3.0 * s2) * s1.position +
                                      (s3 - s2) * dt * s1.velocityIn;
            Eigen::Vector3d expected = orbit.positionAtTime(s0.t + s * dt);
            maxError = std::max(maxError, (plotted - expected).norm());
        }
    }

    return maxError;
}

// A closed square, one side per day.
std::filesystem::path
writeSquare(std::string_view name, bool withVelocities)
{
    constexpr double corners[5][2] = { { 0, 0 }, { Side, 0 }, { Side, Side }, { 0, Side }, { 0, 0 } };
    auto path = std::filesystem::temp_directory_path() / name;
    std::ofstream out(path);
    out.precision(17);
    for (int i = 0; i < 5; ++i)
    {
        out << StartTime + i << ' ' << corners[i][0] << ' ' << corners[i][1] << " 0";
        // Velocities that do not follow the square, in km/s.
        if (withVelocities)
            out << " 0.01 0.01 0.01";
        out << '\n';
    }
    return path;
}

std::shared_ptr<const ephem::Orbit>
loadSquare(std::string_view name,
           bool withVelocities,
           ephem::TrajectoryInterpolation interpolation,
           ephem::TrajectoryPrecision precision)
{
    auto path = writeSquare(name, withVelocities);
    auto orbit = ephem::LoadSampledTrajectory(path, interpolation, precision);
    std::filesystem::remove(path);
    return orbit;
}

} // end unnamed namespace

TEST_SUITE_BEGIN("Sampled trajectories");

TEST_CASE("Plotted linear xyz trajectory follows straight segments")
{
    using ephem::TrajectoryInterpolation;
    using ephem::TrajectoryPrecision;

    auto orbitD = loadSquare("celestia-test-square-d.xyz", false,
                             TrajectoryInterpolation::Linear, TrajectoryPrecision::Double);
    REQUIRE(orbitD != nullptr);
    CHECK(maxPlotError(*orbitD) < Tolerance);

    auto orbitF = loadSquare("celestia-test-square-f.xyz", false,
                             TrajectoryInterpolation::Linear, TrajectoryPrecision::Single);
    REQUIRE(orbitF != nullptr);
    CHECK(maxPlotError(*orbitF) < Tolerance);
}

TEST_CASE("Plotted linear xyzv trajectory follows straight segments")
{
    using ephem::TrajectoryInterpolation;
    using ephem::TrajectoryPrecision;

    auto orbit = loadSquare("celestia-test-square-d.xyzv", true,
                            TrajectoryInterpolation::Linear, TrajectoryPrecision::Double);
    REQUIRE(orbit != nullptr);
    CHECK(maxPlotError(*orbit) < Tolerance);
}

TEST_CASE("Plotted cubic trajectories match the interpolated positions")
{
    using ephem::TrajectoryInterpolation;
    using ephem::TrajectoryPrecision;

    auto orbitXYZ = loadSquare("celestia-test-square-cubic.xyz", false,
                               TrajectoryInterpolation::Cubic, TrajectoryPrecision::Double);
    REQUIRE(orbitXYZ != nullptr);
    CHECK(maxPlotError(*orbitXYZ) < Tolerance);

    auto orbitXYZV = loadSquare("celestia-test-square-cubic.xyzv", true,
                                TrajectoryInterpolation::Cubic, TrajectoryPrecision::Double);
    REQUIRE(orbitXYZV != nullptr);
    CHECK(maxPlotError(*orbitXYZV) < Tolerance);
}

TEST_SUITE_END();
