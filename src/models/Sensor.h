#pragma once

// ── Standardowe biblioteki ────────────────────────────────────────────────────
#include <string>            // std::string – nazwy parametrów

// ── Biblioteka JSON ───────────────────────────────────────────────────────────
#include <nlohmann/json.hpp> // do_json/from_json – serializacja

/**
 * @file Sensor.h
 * @brief Model czujnika (stanowiska pomiarowego) stacji GIOŚ (API v1)
 */

/**
 * @brief Dane jednego czujnika (stanowiska pomiarowego) na stacji.
 *
 * Każda stacja może mieć wiele czujników – każdy mierzy inny parametr.
 * Przykład: stacja w Krakowie ma czujniki PM10, PM2.5, NO2, CO, O3.
 *
 * Wypełniany przez GiosApiClient::parseCzujnik() na podstawie odpowiedzi API.
 *
 * Relacja: Station (1) → Sensor (wiele)
 * Jedna stacja ma wiele czujników, każdy czujnik należy do jednej stacji.
 */
struct Sensor {
    // ── Identyfikacja ─────────────────────────────────────────────────────────
    int         id          = 0; ///< Unikalne ID czujnika w bazie GIOŚ (np. 92)
    int         stationId   = 0; ///< ID stacji do której należy czujnik (klucz obcy)

    // ── Mierzony parametr ─────────────────────────────────────────────────────
    std::string paramName;       ///< Pełna nazwa (np. "pył zawieszony PM10")
    std::string paramFormula;    ///< Symbol chemiczny / skrót (np. "PM10", "NO2")
    std::string paramCode;       ///< Kod parametru w systemie GIOŚ (np. "PM10")
    int         idParam     = 0; ///< Numeryczne ID parametru w bazie GIOŚ
};

// ══════════════════════════════════════════════════════════════════════════════
// SERIALIZACJA JSON – zapis i odczyt z lokalnej bazy danych
// ══════════════════════════════════════════════════════════════════════════════

/**
 * @brief Konwertuje Sensor → JSON (zapis do bazy lokalnej).
 */
inline void to_json(nlohmann::json& j, const Sensor& s) {
    j = {
        {"id",           s.id},
        {"stationId",    s.stationId},
        {"paramName",    s.paramName},
        {"paramFormula", s.paramFormula},
        {"paramCode",    s.paramCode},
        {"idParam",      s.idParam}
    };
}

/**
 * @brief Konwertuje JSON → Sensor (odczyt z bazy lokalnej).
 *
 * id i stationId są obowiązkowe (at() rzuca wyjątek gdy brak).
 * Pozostałe pola są opcjonalne – contains() sprawdza czy istnieją.
 */
inline void from_json(const nlohmann::json& j, Sensor& s) {
    j.at("id").get_to(s.id);           // obowiązkowe – bez ID czujnik jest bezużyteczny
    j.at("stationId").get_to(s.stationId); // obowiązkowe – musimy wiedzieć do której stacji

    // Pola opisowe – opcjonalne dla wstecznej kompatybilności ze starszymi plikami bazy
    if (j.contains("paramName"))    j.at("paramName").get_to(s.paramName);
    if (j.contains("paramFormula")) j.at("paramFormula").get_to(s.paramFormula);
    if (j.contains("paramCode"))    j.at("paramCode").get_to(s.paramCode);
    if (j.contains("idParam"))      j.at("idParam").get_to(s.idParam);
}
