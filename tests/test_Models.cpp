/**
 * @file test_Models.cpp
 * @brief Testy jednostkowe serializacji modeli JSON (Google Test)
 */

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include "../src/models/Station.h"
#include "../src/models/Sensor.h"
#include "../src/models/Measurement.h"

using json = nlohmann::json;

// ── Station ────────────────────────────────────────────────────────────────

TEST(StationTest, SerializacjaIDeserializacja) {
    Station s;
    s.id           = 14;
    s.kod          = "DsCzerStraza";
    s.stationName  = "Czerniawa";
    s.gegrLat      = 50.912475;
    s.gegrLon      = 15.312190;
    s.cityId       = 142;
    s.cityName     = "Czerniawa";
    s.communeName  = "Świeradów-Zdrój";
    s.districtName = "lubański";
    s.provinceName = "DOLNOŚLĄSKIE";
    s.addressStreet= "ul. Leśna 7";

    json j = s;
    Station s2 = j.get<Station>();

    EXPECT_EQ(s2.id,            s.id);
    EXPECT_EQ(s2.kod,           s.kod);
    EXPECT_EQ(s2.stationName,   s.stationName);
    EXPECT_NEAR(s2.gegrLat,     s.gegrLat, 1e-6);
    EXPECT_NEAR(s2.gegrLon,     s.gegrLon, 1e-6);
    EXPECT_EQ(s2.cityName,      s.cityName);
    EXPECT_EQ(s2.communeName,   s.communeName);
    EXPECT_EQ(s2.provinceName,  s.provinceName);
}

// ── Sensor ─────────────────────────────────────────────────────────────────

TEST(SensorTest, SerializacjaIDeserializacja) {
    Sensor c;
    c.id           = 92;
    c.stationId    = 14;
    c.paramName    = "pył zawieszony PM10";
    c.paramFormula = "PM10";
    c.paramCode    = "PM10";
    c.idParam      = 3;

    json j = c;
    Sensor c2 = j.get<Sensor>();

    EXPECT_EQ(c2.id,           c.id);
    EXPECT_EQ(c2.stationId,    c.stationId);
    EXPECT_EQ(c2.paramName,    c.paramName);
    EXPECT_EQ(c2.paramFormula, c.paramFormula);
    EXPECT_EQ(c2.idParam,      c.idParam);
}

// ── MeasurementValue ───────────────────────────────────────────────────────

TEST(MeasurementValueTest, ZWartoscia) {
    MeasurementValue mv;
    mv.date  = "2025-04-01 12:00:00";
    mv.value = 33.7;

    json j = mv;
    MeasurementValue mv2 = j.get<MeasurementValue>();

    EXPECT_EQ(mv2.date, mv.date);
    ASSERT_TRUE(mv2.value.has_value());
    EXPECT_NEAR(mv2.value.value(), 33.7, 1e-6);
}

TEST(MeasurementValueTest, BezWartosci) {
    MeasurementValue mv;
    mv.date  = "2025-04-01 13:00:00";
    mv.value = std::nullopt;

    json j = mv;
    EXPECT_TRUE(j["value"].is_null());

    MeasurementValue mv2 = j.get<MeasurementValue>();
    EXPECT_FALSE(mv2.value.has_value());
}

// ── MeasurementData ────────────────────────────────────────────────────────

TEST(MeasurementDataTest, SerializacjaIDeserializacja) {
    MeasurementData md;
    md.key      = "PM2.5";
    md.sensorId = 1234;
    md.values.push_back({"2025-04-01 10:00:00", 12.5});
    md.values.push_back({"2025-04-01 11:00:00", std::nullopt});

    json j = md;
    MeasurementData md2 = j.get<MeasurementData>();

    EXPECT_EQ(md2.key,      md.key);
    EXPECT_EQ(md2.sensorId, md.sensorId);
    ASSERT_EQ(md2.values.size(), 2u);
    ASSERT_TRUE(md2.values[0].value.has_value());
    EXPECT_NEAR(md2.values[0].value.value(), 12.5, 1e-6);
    EXPECT_FALSE(md2.values[1].value.has_value());
}
