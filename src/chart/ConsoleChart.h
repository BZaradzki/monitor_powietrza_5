#pragma once

// ── Standardowe biblioteki ────────────────────────────────────────────────────
#include <string> // std::string – tekst (tytuł wykresu)

// ── Własne modele ─────────────────────────────────────────────────────────────
#include "../models/Measurement.h" // MeasurementData – dane pomiarowe do narysowania

/**
 * @file ConsoleChart.h
 * @brief Wykres ASCII wyświetlany w konsoli (wersja tekstowa aplikacji)
 */

/**
 * @brief Klasa rysująca wykres liniowy ze znaków ASCII w terminalu.
 *
 * Używana w wersji konsolowej aplikacji (monitor.exe).
 * Wersja GUI (monitor_gui.exe) używa zamiast tego ChartWidget z QPainter.
 *
 * Przykład jak wygląda wykres w terminalu:
 * @code
 *   ════════════════════════════
 *        Warszawa – PM10
 *   ════════════════════════════
 *   45.2  │         *
 *   38.1  │       *---*
 *   31.0  │     *-
 *   23.9  │   *-
 *         └────────────────────
 *           04-22 04-22 04-22
 * @endcode
 *
 * @par Wzorzec projektowy – Static Factory
 * Metoda rysuj() jest statyczna – nie trzeba tworzyć obiektu klasy
 * żeby jej użyć. Piszemy ConsoleChart::rysuj(...) bez new ConsoleChart().
 * Ma to sens bo klasa nie przechowuje żadnego stanu między wywołaniami.
 */
class ConsoleChart {
public:
    /// @brief Szerokość obszaru rysowania wykresu w znakach
    static constexpr int SZEROKOSC = 72;

    /// @brief Wysokość obszaru rysowania wykresu w liniach
    static constexpr int WYSOKOSC  = 18;

    /**
     * @brief Rysuje wykres liniowy w konsoli.
     *
     * Algorytm działania:
     * 1. Zbiera ważne pomiary (pomija null-e)
     * 2. Odwraca kolejność (API zwraca od najnowszych, wykres od najstarszych)
     * 3. Tworzy siatkę znaków WYSOKOSC × SZEROKOSC wypełnioną spacjami
     * 4. Dla każdego punktu oblicza jego pozycję (kolumna, wiersz) i wstawia '*'
     * 5. Między sąsiednimi punktami rysuje łączniki '-' przez interpolację
     * 6. Wypisuje całą siatkę na ekran z osią Y po lewej i etykietami X na dole
     *
     * @param dane   Dane pomiarowe do wyświetlenia
     * @param tytul  Tytuł wykresu (wyświetlany nad wykresem)
     * @param maxPkt Maksymalna liczba punktów na wykresie.
     *               0 = wyświetl wszystkie.
     *               Domyślnie 48 = ostatnie 48 godzin (pomiary co godzinę)
     */
    static void rysuj(const MeasurementData& dane,
                      const std::string& tytul,
                      int maxPkt = 48);
};
