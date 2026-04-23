#include "JsonDatabase.h"

// ── Biblioteki do plików ──────────────────────────────────────────────────────
#include <fstream> // std::ifstream (odczyt), std::ofstream (zapis)

// ── Biblioteka JSON ───────────────────────────────────────────────────────────
#include <nlohmann/json.hpp> // parsowanie i serializacja JSON

using json = nlohmann::json; // skrót żeby nie pisać nlohmann::json wszędzie

// ══════════════════════════════════════════════════════════════════════════════
// KONSTRUKTOR
// ══════════════════════════════════════════════════════════════════════════════

// Inicjalizacja przez listę inicjalizacyjną ": m_sciezka(sciezkaPliku)"
// To wydajniejszy sposób niż przypisanie w ciele konstruktora
// m_sciezka = prywatna zmienna przechowująca ścieżkę do pliku
JsonDatabase::JsonDatabase(const std::string& sciezkaPliku)
    : m_sciezka(sciezkaPliku) {}

// ══════════════════════════════════════════════════════════════════════════════
// METODY PRYWATNE – odczyt i zapis całego pliku
// ══════════════════════════════════════════════════════════════════════════════

json JsonDatabase::wczytajPlik() const {
    // std::ifstream = strumień do odczytu pliku
    std::ifstream plik(m_sciezka);

    // is_open() = czy udało się otworzyć plik
    // Gdy pliku nie ma (pierwsze uruchomienie) – zwróć pusty obiekt {}
    if (!plik.is_open()) return json::object();

    try {
        json j;
        plik >> j; // operator >> parsuje JSON ze strumienia
        return j;
    } catch (...) {
        // Plik istnieje ale jest uszkodzony (np. przerwany zapis)
        // Zamiast crashować zwracamy pusty obiekt
        return json::object();
    }
}

void JsonDatabase::zapiszPlik(const json& j) const {
    // std::ofstream = strumień do zapisu pliku (tworzy plik jeśli nie istnieje)
    std::ofstream plik(m_sciezka);

    if (!plik.is_open())
        throw std::runtime_error("Nie można otworzyć pliku bazy: " + m_sciezka);

    // dump(2) = serializuj JSON do stringa z wcięciem 2 spacji
    // Dzięki temu plik jest czytelny dla człowieka gdy go otworzy w notatniku
    plik << j.dump(2);
}

bool JsonDatabase::czyBazaIstnieje() const {
    std::ifstream plik(m_sciezka);
    // peek() zagląda na pierwszy znak bez czytania
    // eof() = end of file – plik jest pusty
    return plik.is_open() &&
           plik.peek() != std::ifstream::traits_type::eof();
}

// ══════════════════════════════════════════════════════════════════════════════
// STACJE
// ══════════════════════════════════════════════════════════════════════════════

void JsonDatabase::zapiszStacje(const std::vector<Station>& stacje) {
    // Wczytaj istniejącą zawartość pliku (żeby nie nadpisać czujników/pomiarów)
    json baza = wczytajPlik();

    // Nadpisz sekcję "stacje" nową listą
    baza["stacje"] = json::array(); // utwórz pustą tablicę JSON
    for (const auto& s : stacje)
        // Operator push_back wywołuje to_json(s) zdefiniowane w Station.h
        // które automatycznie konwertuje struct Station na obiekt JSON
        baza["stacje"].push_back(s);

    zapiszPlik(baza); // zapisz cały plik z powrotem
}

std::vector<Station> JsonDatabase::wczytajStacje() const {
    json baza = wczytajPlik();
    std::vector<Station> wynik;

    // contains() = sprawdź czy klucz "stacje" istnieje w JSON
    if (!baza.contains("stacje")) return wynik; // brak stacji w bazie

    for (const auto& item : baza["stacje"]) {
        try {
            // get<Station>() wywołuje from_json() zdefiniowane w Station.h
            // które konwertuje obiekt JSON z powrotem na struct Station
            wynik.push_back(item.get<Station>());
        } catch (...) {
            // Pomiń uszkodzony rekord – nie przerywaj wczytywania pozostałych
        }
    }
    return wynik;
}

// ══════════════════════════════════════════════════════════════════════════════
// CZUJNIKI
// ══════════════════════════════════════════════════════════════════════════════

void JsonDatabase::zapiszCzujniki(int stationId,
                                   const std::vector<Sensor>& czujniki) {
    json baza = wczytajPlik();

    // Jeśli sekcja "czujniki" nie istnieje jeszcze – utwórz ją
    if (!baza.contains("czujniki")) baza["czujniki"] = json::object();

    // Klucz to ID stacji jako string – JSON wymaga stringów jako kluczy obiektów
    // Przykład: baza["czujniki"]["14"] = [...]
    baza["czujniki"][std::to_string(stationId)] = json::array();
    for (const auto& c : czujniki)
        baza["czujniki"][std::to_string(stationId)].push_back(c);

    zapiszPlik(baza);
}

std::vector<Sensor> JsonDatabase::wczytajCzujniki(int stationId) const {
    json baza = wczytajPlik();
    std::vector<Sensor> wynik;

    // ID jako string – bo tak jest zapisane w bazie
    std::string klucz = std::to_string(stationId);

    // Podwójne sprawdzenie: czy istnieje sekcja "czujniki" I czy istnieje klucz tej stacji
    if (!baza.contains("czujniki") || !baza["czujniki"].contains(klucz))
        return wynik; // brak czujników dla tej stacji

    for (const auto& item : baza["czujniki"][klucz]) {
        try { wynik.push_back(item.get<Sensor>()); }
        catch (...) {} // pomiń uszkodzony rekord
    }
    return wynik;
}

// ══════════════════════════════════════════════════════════════════════════════
// POMIARY
// ══════════════════════════════════════════════════════════════════════════════

void JsonDatabase::zapiszPomiary(const MeasurementData& dane) {
    json baza = wczytajPlik();

    if (!baza.contains("pomiary")) baza["pomiary"] = json::object();

    // Klucz to ID czujnika jako string
    // dane jest automatycznie konwertowane na JSON przez to_json() z Measurement.h
    baza["pomiary"][std::to_string(dane.sensorId)] = dane;

    zapiszPlik(baza);
}

std::optional<MeasurementData> JsonDatabase::wczytajPomiary(int sensorId) const {
    json baza = wczytajPlik();
    std::string klucz = std::to_string(sensorId);

    if (!baza.contains("pomiary") || !baza["pomiary"].contains(klucz))
        // std::nullopt = "brak wartości" – czujnik nie ma danych w bazie
        return std::nullopt;

    try {
        // Konwertuj JSON z powrotem na struct MeasurementData
        return baza["pomiary"][klucz].get<MeasurementData>();
    } catch (...) {
        // Dane uszkodzone – zwróć nullopt zamiast crashować
        return std::nullopt;
    }
}
