/**
 * @file test_DataAnalyzer.cpp
 * @brief Testy jednostkowe klasy DataAnalyzer (Google Test)
 */

#include <gtest/gtest.h>
#include "../src/analysis/DataAnalyzer.h"

// ── Pomocnik: tworzy MeasurementData z listy wartości ─────────────────────

static MeasurementData zbudujDane(
    const std::vector<std::pair<std::string, std::optional<double>>>& wejscie,
    const std::string& klucz = "PM10")
{
    MeasurementData md;
    md.key      = klucz;
    md.sensorId = 42;
    for (const auto& [d, v] : wejscie)
        md.values.push_back({d, v});
    return md;
}

// ── Test: brak danych → nullopt ────────────────────────────────────────────

TEST(DataAnalyzerTest, PusteDaneDajaNullopt) {
    MeasurementData md;
    md.key = "PM10";
    EXPECT_FALSE(DataAnalyzer::analizuj(md).has_value());
}

TEST(DataAnalyzerTest, SameNulleDajaaNullopt) {
    auto md = zbudujDane({
        {"2025-01-01 01:00:00", std::nullopt},
        {"2025-01-01 02:00:00", std::nullopt}
    });
    EXPECT_FALSE(DataAnalyzer::analizuj(md).has_value());
}

// ── Test: jeden pomiar ─────────────────────────────────────────────────────

TEST(DataAnalyzerTest, JedenPomiarDajePoprawneMin) {
    auto md = zbudujDane({{"2025-01-01 12:00:00", 33.5}});
    auto w = DataAnalyzer::analizuj(md);
    ASSERT_TRUE(w.has_value());
    EXPECT_DOUBLE_EQ(w->minimum, 33.5);
    EXPECT_DOUBLE_EQ(w->maximum, 33.5);
    EXPECT_DOUBLE_EQ(w->srednia, 33.5);
    EXPECT_EQ(w->liczbaWartosci, 1);
}

// ── Test: minimum i maksimum ───────────────────────────────────────────────

TEST(DataAnalyzerTest, MinMaxPoprawne) {
    auto md = zbudujDane({
        {"2025-01-01 01:00:00", 10.0},
        {"2025-01-01 02:00:00", 50.0},
        {"2025-01-01 03:00:00", 30.0}
    });
    auto w = DataAnalyzer::analizuj(md);
    ASSERT_TRUE(w.has_value());
    EXPECT_DOUBLE_EQ(w->minimum, 10.0);
    EXPECT_DOUBLE_EQ(w->maximum, 50.0);
    EXPECT_EQ(w->dataMinimum, "2025-01-01 01:00:00");
    EXPECT_EQ(w->dataMaximum, "2025-01-01 02:00:00");
}

// ── Test: średnia ─────────────────────────────────────────────────────────

TEST(DataAnalyzerTest, SredniaPoprawna) {
    auto md = zbudujDane({
        {"2025-01-01 01:00:00", 10.0},
        {"2025-01-01 02:00:00", 20.0},
        {"2025-01-01 03:00:00", 30.0}
    });
    auto w = DataAnalyzer::analizuj(md);
    ASSERT_TRUE(w.has_value());
    EXPECT_NEAR(w->srednia, 20.0, 1e-6);
}

// ── Test: null-e są ignorowane ─────────────────────────────────────────────

TEST(DataAnalyzerTest, NulleSaIgnorowane) {
    auto md = zbudujDane({
        {"2025-01-01 01:00:00", 10.0},
        {"2025-01-01 02:00:00", std::nullopt},
        {"2025-01-01 03:00:00", 30.0}
    });
    auto w = DataAnalyzer::analizuj(md);
    ASSERT_TRUE(w.has_value());
    EXPECT_EQ(w->liczbaWartosci, 2);
    EXPECT_NEAR(w->srednia, 20.0, 1e-6);
}

// ── Test: trend rosnący ────────────────────────────────────────────────────

TEST(DataAnalyzerTest, TrendRosnacy) {
    auto md = zbudujDane({
        {"2025-01-01 01:00:00", 10.0},
        {"2025-01-01 02:00:00", 20.0},
        {"2025-01-01 03:00:00", 30.0},
        {"2025-01-01 04:00:00", 40.0}
    });
    auto w = DataAnalyzer::analizuj(md);
    ASSERT_TRUE(w.has_value());
    EXPECT_GT(w->trend, 0.5);
    EXPECT_EQ(w->opisTrendu, "rosnący ↑");
}

// ── Test: trend malejący ───────────────────────────────────────────────────

TEST(DataAnalyzerTest, TrendMalejacy) {
    auto md = zbudujDane({
        {"2025-01-01 01:00:00", 40.0},
        {"2025-01-01 02:00:00", 30.0},
        {"2025-01-01 03:00:00", 20.0},
        {"2025-01-01 04:00:00", 10.0}
    });
    auto w = DataAnalyzer::analizuj(md);
    ASSERT_TRUE(w.has_value());
    EXPECT_LT(w->trend, -0.5);
    EXPECT_EQ(w->opisTrendu, "malejący ↓");
}

// ── Test: trend stabilny ───────────────────────────────────────────────────

TEST(DataAnalyzerTest, TrendStabilny) {
    auto md = zbudujDane({
        {"2025-01-01 01:00:00", 25.0},
        {"2025-01-01 02:00:00", 25.0},
        {"2025-01-01 03:00:00", 25.0}
    });
    auto w = DataAnalyzer::analizuj(md);
    ASSERT_TRUE(w.has_value());
    EXPECT_NEAR(w->trend, 0.0, 0.5);
    EXPECT_EQ(w->opisTrendu, "stabilny →");
}

// ── Test: filtrowanie zakresu dat ──────────────────────────────────────────

TEST(DataAnalyzerTest, FiltrujZakres) {
    auto md = zbudujDane({
        {"2025-01-01 01:00:00", 10.0},
        {"2025-01-01 02:00:00", 20.0},
        {"2025-01-01 03:00:00", 30.0},
        {"2025-01-01 04:00:00", 40.0}
    });
    auto zakres = DataAnalyzer::filtrujZakres(md,
        "2025-01-01 02:00:00", "2025-01-01 03:00:00");
    EXPECT_EQ(zakres.values.size(), 2u);
    EXPECT_EQ(zakres.values[0].date, "2025-01-01 02:00:00");
    EXPECT_EQ(zakres.values[1].date, "2025-01-01 03:00:00");
}

TEST(DataAnalyzerTest, FiltrujZakresNiepasujacy) {
    auto md = zbudujDane({{"2025-01-01 01:00:00", 10.0}});
    auto zakres = DataAnalyzer::filtrujZakres(md,
        "2025-06-01 00:00:00", "2025-06-02 00:00:00");
    EXPECT_TRUE(zakres.values.empty());
}

// ── Test: procent braków ───────────────────────────────────────────────────

TEST(DataAnalyzerTest, ProcentBrakow) {
    auto md = zbudujDane({
        {"2025-01-01 01:00:00", 10.0},
        {"2025-01-01 02:00:00", std::nullopt},
        {"2025-01-01 03:00:00", std::nullopt},
        {"2025-01-01 04:00:00", 40.0}
    });
    EXPECT_NEAR(DataAnalyzer::procentBrakow(md), 50.0, 1e-6);
}

TEST(DataAnalyzerTest, ProcentBrakowBrakDanych) {
    MeasurementData md;
    EXPECT_NEAR(DataAnalyzer::procentBrakow(md), 0.0, 1e-6);
}
