#pragma once
#include <string>
#include <vector>
#include "../api/GiosApiClient.h"
#include "../database/JsonDatabase.h"
#include "../models/Station.h"
#include "../models/Sensor.h"
#include "../models/Measurement.h"

/**
 * @file ConsoleUI.h
 * @brief Konsolowy interfejs użytkownika aplikacji
 */

/**
 * @brief Konsolowy interfejs użytkownika (menu + przepływ danych).
 *
 * Zarządza całą interakcją z użytkownikiem:
 * wyszukiwanie stacji → wybór czujnika → pobieranie/odczyt pomiarów →
 * wykres ASCII → analiza statystyczna.
 *
 * @par Wzorzec projektowy
 * Stosuje wzorzec **Dependency Injection** – zależności (API, baza danych)
 * wstrzykiwane są przez konstruktor, co umożliwia testowanie bez połączenia
 * z siecią.
 */
class ConsoleUI {
public:
    /**
     * @brief Konstruktor – wstrzykuje zależności
     * @param api  Klient API GIOŚ
     * @param baza Lokalna baza danych JSON
     */
    ConsoleUI(GiosApiClient& api, JsonDatabase& baza);

    /**
     * @brief Uruchamia główną pętlę interfejsu (blokujące)
     */
    void uruchom();

private:
    GiosApiClient& m_api;
    JsonDatabase&  m_baza;

    // ── Submenu ─────────────────────────────────────────────────────────
    void menuGlowne();
    void menuWybierzStacje();
    void menuStacje(const std::vector<Station>& stacje);
    void menuCzujniki(const Station& stacja);
    void menuPomiary(const Station& stacja, const Sensor& czujnik,
                     const MeasurementData& dane);

    // ── Helpers ─────────────────────────────────────────────────────────
    static void drukujStacje(const std::vector<Station>& stacje);
    static void drukujCzujniki(const std::vector<Sensor>& czujniki);
    static int         pobierzInt(const std::string& komunikat);
    static std::string pobierzString(const std::string& komunikat);
    static void        poczekajNaEnter();
    static void        wyczysc();
    static void        naglowek(const std::string& tytul);
    static void        separator();

    /**
     * @brief Pyta użytkownika "tak/nie" i zwraca odpowiedź
     * @param komunikat Pytanie do wyświetlenia
     * @return true jeśli odpowiedź to 't' lub 'T'
     */
    static bool pytajTakNie(const std::string& komunikat);
};
