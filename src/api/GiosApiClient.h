#pragma once

// ── Standardowe biblioteki C++ ────────────────────────────────────────────────
#include <string>       // std::string – typ tekstowy
#include <vector>       // std::vector – dynamiczna tablica
#include <future>       // std::async, std::future – wielowątkowość
#include <map>          // std::map – słownik klucz→wartość
#include <stdexcept>    // std::runtime_error – bazowa klasa wyjątków

// ── Nasze własne modele danych ────────────────────────────────────────────────
#include "../models/Station.h"      // model stacji pomiarowej
#include "../models/Sensor.h"       // model czujnika (stanowiska pomiarowego)
#include "../models/Measurement.h"  // model danych pomiarowych

/**
 * @file GiosApiClient.h
 * @brief Klient REST API GIOŚ v1 (JSON-LD)
 */

// ══════════════════════════════════════════════════════════════════════════════
// KLASY WYJĄTKÓW
//
// Zamiast zwracać kody błędów (jak w C), używamy wyjątków C++.
// Dzięki temu błąd "propaguje się" automatycznie w górę stosu wywołań
// aż do miejsca które go obsłuży (blok catch).
// Obie klasy dziedziczą z std::runtime_error który już implementuje
// metodę what() zwracającą opis błędu jako string — nie musimy tego pisać sami.
// ══════════════════════════════════════════════════════════════════════════════

/**
 * @brief Wyjątek rzucany przy problemach z siecią lub błędzie HTTP.
 *
 * Rzucany gdy:
 * - cURL nie może nawiązać połączenia z serwerem (brak internetu)
 * - serwer zwróci kod HTTP inny niż 200 (np. 500, 503)
 * - odpowiedź serwera nie da się sparsować jako JSON
 */
class BladPolaczenia : public std::runtime_error {
public:
    /**
     * @brief Konstruktor – przyjmuje opis błędu
     * @param msg Opis tego co poszło nie tak
     *
     * Słowo kluczowe explicit zapobiega niejawnemu rzutowaniu typów –
     * nie można przez przypadek stworzyć tego wyjątku z czegokolwiek
     * co da się zamienić na string.
     */
    explicit BladPolaczenia(const std::string& msg)
        : std::runtime_error("Błąd połączenia: " + msg) {}
};

/**
 * @brief Wyjątek rzucany gdy stacja/czujnik zwraca HTTP 400.
 *
 * HTTP 400 od GIOŚ oznacza stację archiwalną lub nieaktywną –
 * nie jest to błąd krytyczny, tylko informacja że ta stacja
 * już nie działa. UI obsługuje go cicho (żółty komunikat zamiast
 * czerwonego błędu), dlatego wydzielamy go jako osobną klasę.
 */
class BladBrakuDanych : public std::runtime_error {
public:
    explicit BladBrakuDanych(const std::string& msg)
        : std::runtime_error(msg) {}
};

// ══════════════════════════════════════════════════════════════════════════════
// KLASA GŁÓWNA
// ══════════════════════════════════════════════════════════════════════════════

/**
 * @brief Klient REST API Głównego Inspektoratu Ochrony Środowiska (v1).
 *
 * Odpowiada za całą komunikację z internetowym serwisem GIOŚ.
 * Wysyła zapytania HTTP GET i parsuje odpowiedzi JSON-LD.
 *
 * Nowe API v1 (aktywne od 01.07.2025) zwraca dane w formacie JSON-LD
 * z polskimi nazwami pól (np. "Nazwa stacji" zamiast "stationName").
 *
 * Limity API narzucone przez GIOŚ:
 *  - /station/findAll : 2 żądania/minutę
 *  - /station/sensors : 2 żądania/minutę
 *  - /data/getData    : 1500 żądań/minutę
 *
 * @note Wszystkie metody publiczne są thread-safe – nie przechowują
 *       żadnego mutowalnego stanu między wywołaniami, więc można je
 *       wywoływać równolegle z wielu wątków bez ryzyka wyścigu.
 */
class GiosApiClient {
public:
    /// @brief Bazowy URL API – gdyby GIOŚ zmieniło adres, edytujemy tylko tutaj
    static const std::string BASE_URL;

    /// @brief Liczba stacji na jedną stronę przy paginacji
    static constexpr int PAGE_SIZE = 100;

    // ── Metody publiczne ──────────────────────────────────────────────────────

    /**
     * @brief Pobiera listę wszystkich stacji pomiarowych w Polsce.
     *
     * API zwraca wyniki stronicowane – ta metoda automatycznie
     * pobiera wszystkie strony i skleja je w jeden wektor.
     *
     * @throws BladPolaczenia gdy brak internetu lub błąd serwera
     * @return Wektor wszystkich stacji
     */
    std::vector<Station> pobierzWszystkieStacje();

    /**
     * @brief Pobiera stacje z konkretnego miasta.
     *
     * Wewnętrznie pobiera wszystkie stacje i filtruje je po nazwie miasta.
     * Porównanie jest case-insensitive – "warszawa" znajdzie "Warszawa".
     *
     * @param miasto Szukana fraza (może być fragment nazwy)
     * @throws BladPolaczenia gdy brak internetu
     * @return Wektor stacji których miasto zawiera podaną frazę
     */
    std::vector<Station> pobierzStacjeWMiescie(const std::string& miasto);

    /**
     * @brief Pobiera listę czujników (stanowisk) dla danej stacji.
     *
     * @param stationId ID stacji – bierzemy z listy stacji
     * @throws BladPolaczenia gdy brak internetu
     * @throws BladBrakuDanych gdy stacja jest archiwalna (HTTP 400)
     * @return Lista czujników tej stacji
     */
    std::vector<Sensor> pobierzCzujniki(int stationId);

    /**
     * @brief Pobiera dane pomiarowe z konkretnego czujnika.
     *
     * API zwraca dane z ostatnich 3 dób, od najnowszych do najstarszych.
     *
     * @param sensorId ID czujnika – bierzemy z listy czujników
     * @throws BladPolaczenia gdy brak internetu
     * @throws BladBrakuDanych gdy czujnik jest archiwalny (HTTP 400)
     * @return Dane pomiarowe z datami i wartościami (null gdy brak pomiaru)
     */
    MeasurementData pobierzPomiary(int sensorId);

    /**
     * @brief Pobiera pomiary z wielu czujników jednocześnie (wielowątkowo).
     *
     * Zamiast pobierać czujniki jeden po drugim (sekwencyjnie),
     * uruchamia każde zapytanie w osobnym wątku przez std::async.
     * Dla N czujników czas = max(czas jednego zapytania) zamiast N×czas.
     *
     * @param sensorIds Lista ID czujników do pobrania
     * @return Mapa: ID czujnika → dane pomiarowe (czujniki z błędem są pomijane)
     */
    std::map<int, MeasurementData> pobierzPomiaryConcurrent(
        const std::vector<int>& sensorIds);

private:
    // ── Metody prywatne – szczegóły implementacji ─────────────────────────────

    /**
     * @brief Wykonuje pojedyncze zapytanie HTTP GET.
     *
     * Używa biblioteki libcurl. Przy HTTP 429 (rate limit) automatycznie
     * czeka 35 sekund i ponawia zapytanie – maksymalnie 3 próby.
     *
     * @param url Pełny adres URL do zapytania
     * @return Treść odpowiedzi serwera jako string (JSON)
     * @throws BladPolaczenia gdy cURL zgłosi błąd lub HTTP != 200/400/429
     * @throws BladBrakuDanych gdy HTTP == 400
     */
    std::string wykonajZapytanie(const std::string& url);

    /**
     * @brief Pobiera jedną stronę wyników z endpointu /station/findAll.
     *
     * @param page       Numer strony (zaczyna się od 0)
     * @param totalPages Zmienna wyjściowa – ile stron jest w sumie
     * @return Wektor stacji z tej strony
     */
    std::vector<Station> pobierzStronęStacji(int page, int& totalPages);

    /**
     * @brief Callback wywoływany przez cURL przy odbieraniu danych.
     *
     * cURL może odbierać odpowiedź w kawałkach – ta funkcja jest
     * wywoływana dla każdego kawałka i doklejja go do stringa output.
     * Sygnatura jest narzucona przez API libcurl.
     */
    static size_t callbackZapisu(void* contents, size_t size, size_t nmemb,
                                  std::string* output);

    /// @brief Parsuje obiekt JSON-LD stacji na struct Station
    static Station parseStacja(const nlohmann::json& j);

    /// @brief Parsuje obiekt JSON-LD czujnika na struct Sensor
    static Sensor parseCzujnik(const nlohmann::json& j);

    /**
     * @brief Bezpiecznie pobiera wartość double z JSON.
     *
     * API GIOŚ bywa niekonsekwentne – czasem zwraca liczbę jako string
     * ("50.912475"), czasem jako liczbę (50.912475). Ta funkcja
     * obsługuje oba przypadki.
     */
    static double parseDouble(const nlohmann::json& j, const std::string& key);
};
