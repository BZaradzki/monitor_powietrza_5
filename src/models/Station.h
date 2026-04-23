#pragma once

// ── Standardowe biblioteki ────────────────────────────────────────────────────
#include <string>           // std::string – tekst (nazwa, miasto, województwo)

// ── Biblioteka JSON ───────────────────────────────────────────────────────────
#include <nlohmann/json.hpp> // nlohmann::json – potrzebna do to_json/from_json

/**
 * @file Station.h
 * @brief Model stacji pomiarowej GIOŚ (API v1)
 */

// ══════════════════════════════════════════════════════════════════════════════
// DLACZEGO struct A NIE class?
//
// W C++ struct i class różnią się tylko jednym: w struct pola są domyślnie
// publiczne, w class – prywatne. Używamy struct dla prostych kontenerów danych
// które nie mają logiki – tylko przechowują wartości.
// Station, Sensor, MeasurementData to właśnie takie "worki na dane".
// ══════════════════════════════════════════════════════════════════════════════

/**
 * @brief Dane jednej stacji pomiarowej GIOŚ.
 *
 * Wypełniany przez GiosApiClient::parseStacja() na podstawie odpowiedzi API.
 * Zapisywany/wczytywany przez JsonDatabase do pliku baza_danych.json.
 *
 * Nowe API v1 używa polskich nazw pól w JSON ("Identyfikator stacji" itp.),
 * ale w kodzie C++ używamy krótkich angielskich nazw dla wygody.
 */
struct Station {
    // ── Identyfikacja ─────────────────────────────────────────────────────────
    int         id          = 0;   ///< Unikalne ID stacji w bazie GIOŚ (np. 14)
    std::string kod;               ///< Tekstowy kod stacji (np. "DsCzerStraza")
    std::string stationName;       ///< Pełna nazwa stacji (np. "Czerniawa")

    // ── Lokalizacja geograficzna ──────────────────────────────────────────────
    double      gegrLat     = 0.0; ///< Szerokość geograficzna WGS84 (np. 50.912475)
    double      gegrLon     = 0.0; ///< Długość geograficzna WGS84 (np. 15.312190)

    // ── Adres ─────────────────────────────────────────────────────────────────
    int         cityId      = 0;   ///< ID miasta w bazie GIOŚ
    std::string cityName;          ///< Nazwa miasta (np. "Kraków")
    std::string communeName;       ///< Gmina (np. "Śródmieście")
    std::string districtName;      ///< Powiat (np. "Kraków")
    std::string provinceName;      ///< Województwo (np. "MAŁOPOLSKIE")
    std::string addressStreet;     ///< Ulica (np. "ul. Bulwarowa")

    // = 0 i "" to wartości domyślne – gdy nie podamy nic, pola mają sensowne wartości
    // zamiast losowych śmieci z pamięci
};

// ══════════════════════════════════════════════════════════════════════════════
// SERIALIZACJA JSON – to_json i from_json
//
// nlohmann/json szuka tych funkcji automatycznie gdy piszemy:
//   json j = stacja;           → wywołuje to_json
//   Station s = j.get<Station>() → wywołuje from_json
//
// inline = funkcja może być w pliku .h (nie trzeba osobnego .cpp)
//          bez inline kompilator narzekałby na wielokrotną definicję
// ══════════════════════════════════════════════════════════════════════════════

/**
 * @brief Konwertuje Station → JSON (zapis do bazy lokalnej).
 *
 * Używane przy zapiszStacje() w JsonDatabase.
 * Nazwy kluczy JSON ("stationName", "gegrLat" itp.) są angielskie –
 * to nasz wewnętrzny format bazy, niezależny od API.
 */
inline void to_json(nlohmann::json& j, const Station& s) {
    // Inicjalizacja słownika JSON parami klucz:wartość
    j = {
        {"id",            s.id},
        {"kod",           s.kod},
        {"stationName",   s.stationName},
        {"gegrLat",       s.gegrLat},
        {"gegrLon",       s.gegrLon},
        {"cityId",        s.cityId},
        {"cityName",      s.cityName},
        {"communeName",   s.communeName},
        {"districtName",  s.districtName},
        {"provinceName",  s.provinceName},
        {"addressStreet", s.addressStreet}
    };
}

/**
 * @brief Konwertuje JSON → Station (odczyt z bazy lokalnej).
 *
 * Używane przy wczytajStacje() w JsonDatabase.
 *
 * j.at("id").get_to(s.id) = odczytaj pole "id" i wpisz do s.id
 * j.contains("kod") = sprawdź czy pole istnieje zanim odczytasz
 *   (starsze pliki bazy mogą nie mieć tego pola)
 */
inline void from_json(const nlohmann::json& j, Station& s) {
    // Pola obowiązkowe – at() rzuca wyjątek gdy nie istnieją
    j.at("id").get_to(s.id);
    j.at("stationName").get_to(s.stationName);
    j.at("gegrLat").get_to(s.gegrLat);
    j.at("gegrLon").get_to(s.gegrLon);

    // Pola opcjonalne – contains() sprawdza czy istnieją (wsteczna kompatybilność)
    if (j.contains("kod"))           j.at("kod").get_to(s.kod);
    if (j.contains("cityId"))        j.at("cityId").get_to(s.cityId);
    if (j.contains("cityName"))      j.at("cityName").get_to(s.cityName);
    if (j.contains("communeName"))   j.at("communeName").get_to(s.communeName);
    if (j.contains("districtName"))  j.at("districtName").get_to(s.districtName);
    if (j.contains("provinceName"))  j.at("provinceName").get_to(s.provinceName);
    if (j.contains("addressStreet")) j.at("addressStreet").get_to(s.addressStreet);
}
