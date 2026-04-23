#pragma once

// ── Standardowe biblioteki ────────────────────────────────────────────────────
#include <string>   // std::string – data pomiaru jako tekst
#include <vector>   // std::vector – seria wielu pomiarów
#include <optional> // std::optional – wartość może nie istnieć (null)

// ── Biblioteka JSON ───────────────────────────────────────────────────────────
#include <nlohmann/json.hpp> // do to_json/from_json

/**
 * @file Measurement.h
 * @brief Modele danych pomiarowych GIOŚ (API v1)
 */

// ══════════════════════════════════════════════════════════════════════════════
// DLACZEGO std::optional?
//
// Czujniki mierzą powietrze co godzinę, ale czasem nie dokonują pomiaru
// (awaria sprzętu, brak transmisji danych itp.).
// W takim przypadku API zwraca null zamiast wartości.
//
// Moglibyśmy użyć -1.0 jako "brak pomiaru", ale to myląca konwencja.
// std::optional<double> jest wyraźny: .has_value() == false znaczy "brak danych".
// Nie ma niejednoznaczności.
// ══════════════════════════════════════════════════════════════════════════════

/**
 * @brief Pojedynczy pomiar – jedna godzina, jedna wartość.
 *
 * API GIOŚ zwraca pomiary w parach (data, wartość).
 * Wartość może być null gdy czujnik nie działał w danej godzinie.
 *
 * Przykład: { "Data": "2025-04-22 12:00:00", "Wartość": 15.3 }
 * Lub null: { "Data": "2025-04-22 13:00:00", "Wartość": null }
 */
struct MeasurementValue {
    std::string           date;  ///< Data i czas pomiaru, np. "2025-04-22 12:00:00"
    std::optional<double> value; ///< Wartość w μg/m³, lub nullopt gdy brak pomiaru
};

/**
 * @brief Zestaw wszystkich pomiarów z jednego czujnika.
 *
 * Zawiera kod parametru (np. "PM10") i listę pomiarów z ostatnich 3 dób.
 * API zwraca pomiary od najnowszych do najstarszych.
 *
 * Relacja: Sensor (1) → MeasurementData (1) → MeasurementValue (wiele)
 * Jeden czujnik ma jeden zestaw danych, który zawiera wiele pomiarów.
 */
struct MeasurementData {
    std::string                   key;          ///< Kod parametru (np. "PM10", "NO2")
    int                           sensorId = 0; ///< ID czujnika (ustawiamy sami, API tego nie zwraca)
    std::vector<MeasurementValue> values;       ///< Pomiary od najnowszego do najstarszego
};

// ══════════════════════════════════════════════════════════════════════════════
// SERIALIZACJA JSON
// ══════════════════════════════════════════════════════════════════════════════

/**
 * @brief Konwertuje MeasurementValue → JSON.
 *
 * Gdy value to nullopt (brak pomiaru) – zapisuje null w JSON.
 * Gdy value ma wartość – zapisuje ją jako liczbę.
 *
 * Operator ternary: warunek ? wartość_gdy_true : wartość_gdy_false
 */
inline void to_json(nlohmann::json& j, const MeasurementValue& mv) {
    j["date"]  = mv.date;
    // has_value() = true gdy pomiar istnieje, false gdy null
    j["value"] = mv.value.has_value()
                 ? nlohmann::json(mv.value.value()) // .value() wyciąga double z optional
                 : nlohmann::json(nullptr);          // nullptr = null w JSON
}

/**
 * @brief Konwertuje JSON → MeasurementValue.
 *
 * is_null() sprawdza czy wartość JSON to null.
 * Jeśli null → ustawiamy std::nullopt (brak wartości w optional).
 * Jeśli liczba → wyciągamy ją jako double.
 */
inline void from_json(const nlohmann::json& j, MeasurementValue& mv) {
    j.at("date").get_to(mv.date);
    if (j.at("value").is_null())
        mv.value = std::nullopt;     // null w JSON = brak pomiaru
    else
        mv.value = j.at("value").get<double>(); // liczba w JSON = wartość pomiaru
}

/**
 * @brief Konwertuje MeasurementData → JSON (zapis całego zestawu pomiarów).
 *
 * Zapisujemy key, sensorId i tablicę values.
 * nlohmann/json automatycznie wywołuje to_json(MeasurementValue) dla każdego elementu.
 */
inline void to_json(nlohmann::json& j, const MeasurementData& md) {
    j = {
        {"key",      md.key},
        {"sensorId", md.sensorId},
        {"values",   md.values}  // konwertuje każdy MeasurementValue przez to_json wyżej
    };
}

/**
 * @brief Konwertuje JSON → MeasurementData (odczyt zestawu pomiarów z bazy).
 *
 * key i values są obowiązkowe.
 * sensorId jest opcjonalne (starsze pliki bazy mogą go nie mieć).
 */
inline void from_json(const nlohmann::json& j, MeasurementData& md) {
    j.at("key").get_to(md.key);
    if (j.contains("sensorId")) j.at("sensorId").get_to(md.sensorId);
    // get_to dla wektora automatycznie wywołuje from_json(MeasurementValue) dla każdego elementu
    j.at("values").get_to(md.values);
}
