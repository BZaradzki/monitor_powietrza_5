#pragma once

// ── Standardowe biblioteki ────────────────────────────────────────────────────
#include <string>   // std::string – daty jako tekst ("2025-04-22 12:00:00")
#include <vector>   // std::vector – lista wartości do trendu
#include <optional> // std::optional – wynik może nie istnieć gdy brak danych

// ── Własne modele ─────────────────────────────────────────────────────────────
#include "../models/Measurement.h" // MeasurementData – dane wejściowe do analizy

/**
 * @file DataAnalyzer.h
 * @brief Analiza statystyczna danych pomiarowych
 */

// ══════════════════════════════════════════════════════════════════════════════
// STRUKTURA WynikAnalizy
//
// Prosta struktura (struct) przechowująca wszystkie wyniki analizy.
// Używamy struct zamiast class bo to tylko kontener na dane –
// nie ma metod, nie ma logiki, wszystkie pola są publiczne.
// ══════════════════════════════════════════════════════════════════════════════

/**
 * @brief Struktura przechowująca wyniki analizy statystycznej.
 *
 * Wypełniana przez DataAnalyzer::analizuj() i wyświetlana
 * na kafelkach w GUI oraz w sekcji analizy w konsoli.
 */
struct WynikAnalizy {
    // Wartości statystyczne
    double      minimum        = 0.0; ///< Najniższa zmierzona wartość
    double      maximum        = 0.0; ///< Najwyższa zmierzona wartość
    double      srednia        = 0.0; ///< Średnia arytmetyczna wszystkich pomiarów

    // Kiedy wystąpiły wartości ekstremalne
    std::string dataMinimum;          ///< Data i godzina minimum, np. "2025-04-22 06:00:00"
    std::string dataMaximum;          ///< Data i godzina maksimum

    // Trend – czy wartości rosną czy maleją
    double      trend          = 0.0; ///< Współczynnik regresji: >0 rosnący, <0 malejący
    std::string opisTrendu;           ///< Słowny opis: "rosnący ↑", "malejący ↓", "stabilny →"

    // Informacje o jakości danych
    int         liczbaWartosci = 0;   ///< Ile pomiarów miało wartość (bez null-i)
};

// ══════════════════════════════════════════════════════════════════════════════
// KLASA DataAnalyzer
//
// Wzorzec projektowy: Utility Class
// Wszystkie metody są statyczne – klasa nie przechowuje żadnego stanu.
// Działa jak zestaw funkcji matematycznych zgrupowanych pod jedną nazwą.
// Można wywołać DataAnalyzer::analizuj() bez tworzenia obiektu new DataAnalyzer().
// ══════════════════════════════════════════════════════════════════════════════

/**
 * @brief Klasa do statystycznej analizy danych pomiarowych.
 *
 * Odpowiada za całą matematykę w projekcie:
 * liczenie minimum, maksimum, średniej, trendu i filtrowanie danych.
 *
 * @par Wzorzec projektowy – Utility Class
 * Wszystkie metody są statyczne – klasa nie ma stanu i nie trzeba
 * tworzyć jej obiektu. Działa jak przestrzeń nazw dla funkcji.
 * Dzięki temu jest thread-safe – można wywoływać z wielu wątków naraz.
 */
class DataAnalyzer {
public:

    /**
     * @brief Główna metoda – przeprowadza pełną analizę danych.
     *
     * Oblicza wszystkie statystyki i zwraca je w strukturze WynikAnalizy.
     * Zwraca std::nullopt (brak wartości) gdy wszystkie pomiary to null
     * lub gdy wektor jest pusty – żeby nie zwracać bzdurnych zer.
     *
     * @param dane Dane pomiarowe z czujnika
     * @return WynikAnalizy wypełniony statystykami, lub nullopt gdy brak danych
     */
    static std::optional<WynikAnalizy> analizuj(const MeasurementData& dane);

    /**
     * @brief Filtruje dane zostawiając tylko pomiary z podanego przedziału dat.
     *
     * Porównanie dat działa jako porównanie stringów – to możliwe
     * bo daty są w formacie "YYYY-MM-DD HH:MM:SS" gdzie najpierw jest rok,
     * więc porządek leksykograficzny = porządek chronologiczny.
     *
     * Przykład: od="2025-04-22 00:00:00", do_="2025-04-22 23:59:59"
     * zwróci tylko pomiary z 22 kwietnia.
     *
     * @param dane Oryginalne dane pomiarowe
     * @param od   Data początku zakresu (format "YYYY-MM-DD HH:MM:SS")
     * @param do_  Data końca zakresu   (format "YYYY-MM-DD HH:MM:SS")
     *             (do_ z podkreślnikiem bo "do" to słowo kluczowe C++)
     * @return Nowy obiekt MeasurementData z przefiltrowanymi pomiarami
     */
    static MeasurementData filtrujZakres(const MeasurementData& dane,
                                          const std::string& od,
                                          const std::string& do_);

    /**
     * @brief Oblicza jaki procent pomiarów to null (brak danych).
     *
     * Przydatne do oceny jakości danych stacji.
     * Stacja z 50% braków jest mało wiarygodna.
     *
     * @param dane Dane pomiarowe
     * @return Procent brakujących pomiarów od 0.0 do 100.0
     */
    static double procentBrakow(const MeasurementData& dane);

private:

    /**
     * @brief Oblicza trend metodą regresji liniowej (MNK).
     *
     * Regresja liniowa to matematyczna metoda dopasowania prostej
     * do serii punktów. Zwraca współczynnik kierunkowy tej prostej:
     * - wartość dodatnia = linia idzie w górę = trend rosnący
     * - wartość ujemna  = linia idzie w dół  = trend malejący
     * - wartość bliska 0 = linia pozioma      = trend stabilny
     *
     * Próg ±0.5 do rozróżnienia trendów jest arbitralny –
     * można go dostosować do potrzeb.
     *
     * @param wartosci Wektor samych wartości liczbowych (bez null-i, bez dat)
     * @return Współczynnik kierunkowy prostej regresji
     */
    static double obliczTrend(const std::vector<double>& wartosci);
};
