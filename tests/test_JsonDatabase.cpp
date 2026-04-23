/**
 * @file test_JsonDatabase.cpp
 * @brief Testy jednostkowe klasy JsonDatabase (Google Test)
 */

#include <gtest/gtest.h>
#include <filesystem>
#include "../src/database/JsonDatabase.h"

namespace fs = std::filesystem;

// ── Fixture: tymczasowy plik bazy ─────────────────────────────────────────

class JsonDatabaseTest : public ::testing::Test {
protected:
    const std::string PLIK = "test_baza_tmp.json";

    void TearDown() override {
        // Usuń plik po każdym teście
        if (fs::exists(PLIK)) fs::remove(PLIK);
    }

    JsonDatabase makeBaza() { return JsonDatabase(PLIK); }
};

// ── Test: baza nie istnieje ────────────────────────────────────────────────

TEST_F(JsonDatabaseTest, BazaNieIstnieje) {
    JsonDatabase db(PLIK);
    EXPECT_FALSE(db.czyBazaIstnieje());
}

// ── Test: zapis i odczyt stacji ────────────────────────────────────────────

TEST_F(JsonDatabaseTest, ZapisOdczytStacji) {
    auto db = makeBaza();

    Station s;
    s.id          = 99;
    s.stationName = "Testowa stacja";
    s.gegrLat     = 52.0;
    s.gegrLon     = 21.0;
    s.cityName    = "Testowo";
    s.provinceName= "TESTOWE";

    db.zapiszStacje({s});
    EXPECT_TRUE(db.czyBazaIstnieje());

    auto wynik = db.wczytajStacje();
    ASSERT_EQ(wynik.size(), 1u);
    EXPECT_EQ(wynik[0].id,          s.id);
    EXPECT_EQ(wynik[0].stationName, s.stationName);
    EXPECT_NEAR(wynik[0].gegrLat,   s.gegrLat, 1e-6);
    EXPECT_EQ(wynik[0].cityName,    s.cityName);
}

TEST_F(JsonDatabaseTest, WczytajStacjeBrakDanych) {
    auto db = makeBaza();
    EXPECT_TRUE(db.wczytajStacje().empty());
}

// ── Test: zapis i odczyt czujników ────────────────────────────────────────

TEST_F(JsonDatabaseTest, ZapisOdczytCzujnikow) {
    auto db = makeBaza();

    Sensor c;
    c.id           = 777;
    c.stationId    = 99;
    c.paramName    = "pył zawieszony PM10";
    c.paramFormula = "PM10";
    c.paramCode    = "PM10";
    c.idParam      = 3;

    db.zapiszCzujniki(99, {c});

    auto wynik = db.wczytajCzujniki(99);
    ASSERT_EQ(wynik.size(), 1u);
    EXPECT_EQ(wynik[0].id,           c.id);
    EXPECT_EQ(wynik[0].paramFormula, c.paramFormula);
    EXPECT_EQ(wynik[0].stationId,    c.stationId);
}

TEST_F(JsonDatabaseTest, WczytajCzujnikiInnejStacji) {
    auto db = makeBaza();
    Sensor c; c.id = 1; c.stationId = 10;
    db.zapiszCzujniki(10, {c});
    // Pytamy o stację 99, której nie ma → pusty wektor
    EXPECT_TRUE(db.wczytajCzujniki(99).empty());
}

// ── Test: zapis i odczyt pomiarów ─────────────────────────────────────────

TEST_F(JsonDatabaseTest, ZapisOdczytPomiarow) {
    auto db = makeBaza();

    MeasurementData md;
    md.key      = "NO2";
    md.sensorId = 555;
    md.values.push_back({"2025-04-01 12:00:00", 15.5});
    md.values.push_back({"2025-04-01 13:00:00", std::nullopt});
    md.values.push_back({"2025-04-01 14:00:00", 22.0});

    db.zapiszPomiary(md);

    auto wynik = db.wczytajPomiary(555);
    ASSERT_TRUE(wynik.has_value());
    EXPECT_EQ(wynik->key,      md.key);
    EXPECT_EQ(wynik->sensorId, md.sensorId);
    ASSERT_EQ(wynik->values.size(), 3u);

    EXPECT_EQ(wynik->values[0].date, "2025-04-01 12:00:00");
    ASSERT_TRUE(wynik->values[0].value.has_value());
    EXPECT_NEAR(wynik->values[0].value.value(), 15.5, 1e-6);

    EXPECT_FALSE(wynik->values[1].value.has_value());

    ASSERT_TRUE(wynik->values[2].value.has_value());
    EXPECT_NEAR(wynik->values[2].value.value(), 22.0, 1e-6);
}

TEST_F(JsonDatabaseTest, WczytajPomiaryCzujnikaNieistnieje) {
    auto db = makeBaza();
    EXPECT_FALSE(db.wczytajPomiary(999).has_value());
}

// ── Test: nadpisanie stacji ────────────────────────────────────────────────

TEST_F(JsonDatabaseTest, NadpisanieStacji) {
    auto db = makeBaza();
    Station s1; s1.id = 1; s1.stationName = "Stara";
    Station s2; s2.id = 2; s2.stationName = "Nowa";
    db.zapiszStacje({s1});
    db.zapiszStacje({s2});
    auto wynik = db.wczytajStacje();
    ASSERT_EQ(wynik.size(), 1u);
    EXPECT_EQ(wynik[0].stationName, "Nowa");
}
