#include <cmath>
#include <memory>

#include <celengine/observer.h>

#include <doctest.h>

using celestia::engine::ObserverSettings;

namespace
{

constexpr double FrameTime = 1.0 / 60.0; // seconds

// Advance the observer at 60 frames per second for the given number of
// real-time seconds and return the elapsed simulation time in seconds.
double
runFrames(Observer& observer, double seconds, double timeScale)
{
    double startTime = observer.getTime();
    auto frames = static_cast<int>(std::lround(seconds / FrameTime));
    for (int i = 0; i < frames; ++i)
        observer.update(FrameTime, timeScale);

    return (observer.getTime() - startTime) * 86400.0;
}

} // end unnamed namespace

TEST_SUITE_BEGIN("Observer");

TEST_CASE("Observer time advances at the time rate far from J2000")
{
    Observer observer(std::make_shared<ObserverSettings>());

    SUBCASE("Present day")
    {
        observer.setTime(2461000.5);
        CHECK(runFrames(observer, 60.0, 1.0) == doctest::Approx(60.0).epsilon(1.0e-6));
    }

    SUBCASE("Frame step smaller than half the spacing of doubles")
    {
        // Doubles near 2.5e9 days are about 0.04 s apart, so a 1/60 s step
        // is rounded away when it is added on its own.
        observer.setTime(2.5e9);
        CHECK(runFrames(observer, 60.0, 1.0) == doctest::Approx(60.0).epsilon(1.0e-3));
    }

    SUBCASE("Frame step larger than half the spacing of doubles")
    {
        // Doubles near 1.5e9 days are about 0.02 s apart, so each 1/60 s
        // step is rounded up when it is added on its own.
        observer.setTime(1.5e9);
        CHECK(runFrames(observer, 60.0, 1.0) == doctest::Approx(60.0).epsilon(1.0e-3));
    }

    SUBCASE("Near the end of the supported range")
    {
        // Doubles near 7e11 days are about 10 s apart.
        observer.setTime(7.0e11);
        CHECK(runFrames(observer, 60.0, 100.0) == doctest::Approx(6000.0).epsilon(1.0e-2));
        observer.setTime(-7.0e11);
        CHECK(runFrames(observer, 60.0, -100.0) == doctest::Approx(-6000.0).epsilon(1.0e-2));
    }
}

TEST_CASE("Observer time is exact after setTime")
{
    Observer observer(std::make_shared<ObserverSettings>());
    observer.setTime(2.5e9);
    runFrames(observer, 1.0, 1.0);
    observer.setTime(2.5e9);
    CHECK(observer.getTime() == 2.5e9);
    observer.update(0.0, 1.0);
    CHECK(observer.getTime() == 2.5e9);
}

TEST_CASE("Observer time stays clamped to the supported range")
{
    Observer observer(std::make_shared<ObserverSettings>());
    observer.setTime(7.3e11);
    double clamped = 0.0;
    for (int i = 0; i < 10; ++i)
    {
        observer.update(1.0, 1.0e12);
        clamped = observer.getTime();
    }

    // Running backwards from the limit must move away from it at once.
    observer.update(1.0, -1.0e6);
    CHECK(observer.getTime() < clamped);
    CHECK(clamped - observer.getTime() == doctest::Approx(1.0e6 / 86400.0).epsilon(1.0e-3));
}

TEST_SUITE_END();
