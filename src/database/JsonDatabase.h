#pragma once

// ── Standardowe biblioteki ────────────────────────────────────────────────────
#include <string>   // std::string – ścieżka do pliku bazy
#include <vector>   // std::vector – lista stacji/czujników
#include <optional> // std::optional – wynik może nie istnieć gdy brak danych w bazie

// ── nlohmann/json – potrzebne do deklaracji prywatnych metod ─────────────────
#include <nlohmann/json.hpp>

// ── Własne modele ─────────────────────────────────────────────────────────────
#include "../models/Station.h"     // Station – co zapisujemy/wczytujemy
#include "../models/Sensor.h"      // Sensor  – co zapisujemy/wczytujemy
#include "../models/Measurement.h" // MeasurementData – co zapisujemy/wczytujemy

/**
 * @file JsonDatabase.h
 * @brief Lokalna baza danych w formacie JSON
 */

/**
 * @brief Lokalna baza danych zapisywana w pliku JSON na dysku.
 *
 * Rozwiązuje problem braku internetu – gdy API GIOŚ jest niedostępne,
 * aplikacja wczytuje ostatnio pobrane dane z tego pliku.
 *
 * Wszystkie dane trzymane są w jednym pliku (domyślnie baza_danych.json)
 * o następującej strukturze:
 *
 * @code
 * {
 *   "stacje": [
 *     { "id": 14, "stationName": "Czerniawa", ... },
 *     { "id": 92, "stationName": "Kraków", ... }
 *   ],
 *   "czujniki": {
 *     "14": [ { "id": 92, "paramFormula": "PM10", ... } ],
 *     "92": [ { "id": 101, "paramFormula": "NO2", ... } ]
 *   },
 *   "pomiary": {
 *     "92":  { "key": "PM10", "values": [...] },
 *     "101": { "key": "NO2",  "values": [...] }
 *   }
 * }
 * @endcode
 *
 * Klucze w "czujniki" i "pomiary" to ID jako string (bo JSON nie obsługuje
 * liczb jako kluczy obiektów – tylko stringi mogą być kluczami).
 *
 * Klasa jest odporna na uszkodzony plik – gdy plik jest pusty, nie istnieje
 * lub zawiera błędny JSON, metody wczytujące zwracają puste struktury
 * zamiast rzucać wyjątek.
 */
class JsonDatabase {
public:

    /**
     * @brief Konstruktor – przyjmuje ścieżkę do pliku bazy.
     *
     * Plik nie musi istnieć w momencie tworzenia obiektu.
     * Zostanie utworzony przy pierwszym zapisie.
     *
     * @param sciezkaPliku Ścieżka do pliku JSON, np. "baza_danych.json"
     *                     Plik tworzony jest w katalogu z którego uruchomiono program.
     */
    explicit JsonDatabase(const std::string& sciezkaPliku);

    // ── Stacje ───────────────────────────────────────────────────────────────

    /**
     * @brief Zapisuje listę stacji do bazy (nadpisuje poprzednią listę).
     *
     * Wywoływana automatycznie po pobraniu stacji z API
     * żeby następnym razem można je wczytać bez internetu.
     *
     * @param stacje Wektor stacji do zapisania
     * @throws std::runtime_error gdy nie można otworzyć pliku do zapisu
     */
    void zapiszStacje(const std::vector<Station>& stacje);

    /**
     * @brief Wczytuje stacje z lokalnej bazy.
     * @return Wektor stacji, lub pusty wektor gdy brak danych w bazie
     */
    std::vector<Station> wczytajStacje() const;

    // ── Czujniki ─────────────────────────────────────────────────────────────

    /**
     * @brief Zapisuje czujniki dla konkretnej stacji.
     *
     * Czujniki każdej stacji trzymane są osobno pod kluczem będącym
     * ID stacji (jako string), np. "czujniki": { "14": [...] }
     *
     * @param stationId ID stacji której czujniki zapisujemy
     * @param czujniki  Lista czujników tej stacji
     */
    void zapiszCzujniki(int stationId, const std::vector<Sensor>& czujniki);

    /**
     * @brief Wczytuje czujniki dla konkretnej stacji.
     * @param stationId ID stacji której czujniki chcemy
     * @return Lista czujników, lub pusty wektor gdy brak w bazie
     */
    std::vector<Sensor> wczytajCzujniki(int stationId) const;

    // ── Pomiary ──────────────────────────────────────────────────────────────

    /**
     * @brief Zapisuje dane pomiarowe dla konkretnego czujnika.
     *
     * Dane każdego czujnika trzymane są osobno pod kluczem będącym
     * ID czujnika (jako string), np. "pomiary": { "92": {...} }
     *
     * @param dane Dane pomiarowe do zapisania (dane.sensorId musi być wypełniony)
     */
    void zapiszPomiary(const MeasurementData& dane);

    /**
     * @brief Wczytuje dane pomiarowe dla konkretnego czujnika.
     * @param sensorId ID czujnika którego dane chcemy
     * @return Dane pomiarowe opakowane w optional,
     *         lub std::nullopt gdy brak danych w bazie
     */
    std::optional<MeasurementData> wczytajPomiary(int sensorId) const;

    /**
     * @brief Sprawdza czy plik bazy istnieje i nie jest pusty.
     *
     * Używane do sprawdzenia czy można zaproponować użytkownikowi
     * wczytanie danych lokalnych gdy nie ma internetu.
     *
     * @return true jeśli plik istnieje i zawiera dane
     */
    bool czyBazaIstnieje() const;

private:
    std::string m_sciezka; ///< Ścieżka do pliku bazy (ustawiana w konstruktorze)

    /**
     * @brief Wczytuje cały plik JSON do pamięci.
     *
     * Gdy plik nie istnieje lub jest uszkodzony – zwraca pusty obiekt {}
     * zamiast rzucać wyjątek. Dzięki temu aplikacja nie crashuje
     * przy pierwszym uruchomieniu gdy bazy jeszcze nie ma.
     */
    nlohmann::json wczytajPlik() const;

    /**
     * @brief Zapisuje cały obiekt JSON do pliku.
     *
     * j.dump(2) serializuje JSON z wcięciem 2 spacji – plik jest
     * czytelny dla człowieka gdy go otworzy w notatniku.
     *
     * @throws std::runtime_error gdy nie można otworzyć pliku
     */
    void zapiszPlik(const nlohmann::json& j) const;
};
