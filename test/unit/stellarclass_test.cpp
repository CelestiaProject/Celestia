#include <cstdint>
#include <optional>

#include <doctest.h>

#include <celengine/stellarclass.h>

using celestia::engine::StellarClass;
using celestia::engine::SpectralClass;
using celestia::engine::SpectralSubclass;
using celestia::engine::LuminosityClass;

#define CHECK_NORMAL_STAR(u, _class)                                      \
    do {                                                                  \
        REQUIRE((u).getCategory() == StellarClass::Category::Normal);     \
        REQUIRE((u).getSpectralClass() == _class);                        \
        REQUIRE((u).getSubclass() == SpectralSubclass::C5);               \
        REQUIRE((u).getLuminosityClass() == LuminosityClass::Ia0);        \
    } while (false)

#define CHECK_WHITE_DWARF(u, _class)                                      \
    do {                                                                  \
        REQUIRE((u).getCategory() == StellarClass::Category::WhiteDwarf); \
        REQUIRE((u).getSpectralClass() == _class);                        \
        REQUIRE((u).getSubclass() == SpectralSubclass::C5);               \
        REQUIRE((u).getLuminosityClass() == LuminosityClass::Unknown);    \
    } while (false)

TEST_SUITE_BEGIN("StellarClass");

TEST_CASE("StellarClass packing")
{
    SUBCASE("StellarClass::Spectral_WO")
    {
        StellarClass sc(SpectralClass::WO,
                        SpectralSubclass::C5,
                        LuminosityClass::Ia0);

        std::uint16_t packed;
        std::optional<StellarClass> u;

        SUBCASE("Packed as V1")
        {
            packed = sc.packV1();
            u = StellarClass::unpackV1(packed);
            REQUIRE(u.has_value());
            REQUIRE(u->getCategory() == StellarClass::Category::Unknown);
            REQUIRE(u->getSpectralClass() == SpectralClass::Unknown);
        }
    }

    SUBCASE("StellarClass::Spectral_Y")
    {
        StellarClass sc(SpectralClass::Y,
                        SpectralSubclass::C5,
                        LuminosityClass::Ia0);

        std::uint16_t packed;
        std::optional<StellarClass> u;

        SUBCASE("Packed as V1")
        {
            packed = sc.packV1();
            u = StellarClass::unpackV1(packed);
            REQUIRE(u.has_value());
            REQUIRE(u->getCategory() == StellarClass::Category::Unknown);
            REQUIRE(u->getSpectralClass() == SpectralClass::Unknown);
        }
    }

    SUBCASE("StellarClass::Spectral_Unknown")
    {
        StellarClass sc(SpectralClass::Unknown,
                        SpectralSubclass::C5,
                        LuminosityClass::Ia0);

        std::uint16_t packed;
        std::optional<StellarClass> u;

        SUBCASE("Packed as V1")
        {
            packed = sc.packV1();
            u = StellarClass::unpackV1(packed);
            REQUIRE(u.has_value());
            REQUIRE(u->getCategory() == StellarClass::Category::Unknown);
            REQUIRE(u->getSpectralClass() == SpectralClass::Unknown);
        }
    }

    SUBCASE("StellarClass::Spectral_C")
    {
        StellarClass sc(SpectralClass::C,
                        SpectralSubclass::C5,
                        LuminosityClass::Ia0);

        std::uint16_t packed;
        std::optional<StellarClass> u;

        SUBCASE("Packed as V1")
        {
            packed = sc.packV1();
            u = StellarClass::unpackV1(packed);
            REQUIRE(u.has_value());
            CHECK_NORMAL_STAR(*u, SpectralClass::C);
        }
    }

    SUBCASE("StellarClass::Spectral_L")
    {
        StellarClass sc(SpectralClass::L,
                        SpectralSubclass::C5,
                        LuminosityClass::Ia0);

        std::uint16_t packed;
        std::optional<StellarClass> u;

        SUBCASE("Packed as V1")
        {
            packed = sc.packV1();
            u = StellarClass::unpackV1(packed);
            REQUIRE(u.has_value());
            CHECK_NORMAL_STAR(*u, SpectralClass::L);
        }
    }


    SUBCASE("StellarClass::Spectral_T")
    {
        StellarClass sc(SpectralClass::T,
                        SpectralSubclass::C5,
                        LuminosityClass::Ia0);

        std::uint16_t packed;
        std::optional<StellarClass> u;

        SUBCASE("Packed as V1")
        {
            packed = sc.packV1();
            u = StellarClass::unpackV1(packed);
            REQUIRE(u.has_value());
            CHECK_NORMAL_STAR(*u, SpectralClass::T);
        }
    }

    SUBCASE("StellarClass::Spectral_DO")
    {
        StellarClass sc(SpectralClass::DO,
                        SpectralSubclass::C5,
                        LuminosityClass::Ia0);

        std::uint16_t packed;
        std::optional<StellarClass> u;

        SUBCASE("Packed as V1")
        {
            packed = sc.packV1();
            u = StellarClass::unpackV1(packed);
            REQUIRE(u.has_value());
            CHECK_WHITE_DWARF(*u, SpectralClass::DO);
        }
    }
}

TEST_CASE("StellarClass parsing")
{
    SUBCASE("Luminosity class I-a0")
    {
        StellarClass sc = StellarClass::parse("A9I-a0");
        REQUIRE(sc.getCategory() == StellarClass::Category::Normal);
        REQUIRE(sc.getSpectralClass() == SpectralClass::A);
        REQUIRE(sc.getSubclass() == SpectralSubclass::C9);
        REQUIRE(sc.getLuminosityClass() == LuminosityClass::Ia0);
    }

    SUBCASE("Luminosity class Ia-0")
    {
        StellarClass sc = StellarClass::parse("K Ia-0");
        REQUIRE(sc.getCategory() == StellarClass::Category::Normal);
        REQUIRE(sc.getSpectralClass() == SpectralClass::K);
        REQUIRE(sc.getSubclass() == SpectralSubclass::Unknown);
        REQUIRE(sc.getLuminosityClass() == LuminosityClass::Ia0);
    }

    SUBCASE("Luminosity class Ia0")
    {
        StellarClass sc = StellarClass::parse("M3Ia0");
        REQUIRE(sc.getCategory() == StellarClass::Category::Normal);
        REQUIRE(sc.getSpectralClass() == SpectralClass::M);
        REQUIRE(sc.getSubclass() == SpectralSubclass::C3);
        REQUIRE(sc.getLuminosityClass() == LuminosityClass::Ia0);
    }

    SUBCASE("Luminosity class Ia")
    {
        StellarClass sc = StellarClass::parse("F7Ia");
        REQUIRE(sc.getCategory() == StellarClass::Category::Normal);
        REQUIRE(sc.getSpectralClass() == SpectralClass::F);
        REQUIRE(sc.getSubclass() == SpectralSubclass::C7);
        REQUIRE(sc.getLuminosityClass() == LuminosityClass::Ia);
    }

    SUBCASE("Luminosity class I-a")
    {
        StellarClass sc = StellarClass::parse("G4 I-a");
        REQUIRE(sc.getCategory() == StellarClass::Category::Normal);
        REQUIRE(sc.getSpectralClass() == SpectralClass::G);
        REQUIRE(sc.getSubclass() == SpectralSubclass::C4);
        REQUIRE(sc.getLuminosityClass() == LuminosityClass::Ia);
    }

    SUBCASE("Luminosity class Ib")
    {
        StellarClass sc = StellarClass::parse("B6 Ib");
        REQUIRE(sc.getCategory() == StellarClass::Category::Normal);
        REQUIRE(sc.getSpectralClass() == SpectralClass::B);
        REQUIRE(sc.getSubclass() == SpectralSubclass::C6);
        REQUIRE(sc.getLuminosityClass() == LuminosityClass::Ib);
    }

    SUBCASE("Luminosity class I-b")
    {
        StellarClass sc = StellarClass::parse("O5I-b");
        REQUIRE(sc.getCategory() == StellarClass::Category::Normal);
        REQUIRE(sc.getSpectralClass() == SpectralClass::O);
        REQUIRE(sc.getSubclass() == SpectralSubclass::C5);
        REQUIRE(sc.getLuminosityClass() == LuminosityClass::Ib);
    }
}

TEST_SUITE_END();
