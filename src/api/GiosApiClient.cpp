#include "GiosApiClient.h"

// ── Biblioteka HTTP ───────────────────────────────────────────────────────────
#include <curl/curl.h>      // libcurl – wysyłanie zapytań HTTP przez internet

// ── Biblioteka JSON ───────────────────────────────────────────────────────────
#include <nlohmann/json.hpp> // parsowanie i tworzenie JSON

// ── Standardowe biblioteki C++ ────────────────────────────────────────────────
#include <algorithm>    // std::transform – do zamiany liter na małe
#include <cctype>       // std::tolower – zamiana jednej litery na małą
#include <map>          // std::map – słownik używany w metodzie wielowątkowej
#include <future>       // std::async, std::future – uruchamianie wątków
#include <iostream>     // std::cerr – wypisywanie ostrzeżeń do konsoli
#include <sstream>      // std::ostringstream – budowanie stringów
#include <thread>       // std::this_thread::sleep_for – zatrzymanie wątku
#include <chrono>       // std::chrono::seconds – jednostka czasu

using json = nlohmann::json; // skrót żeby nie pisać nlohmann::json za każdym razem

// ══════════════════════════════════════════════════════════════════════════════
// FUNKCJE POMOCNICZE (static = widoczne tylko w tym pliku)
// ══════════════════════════════════════════════════════════════════════════════

/**
 * @brief Koduje string do bezpiecznego formatu URL (percent-encoding).
 *
 * Polskie znaki jak ą, ę, ó są niedozwolone w adresach URL.
 * Ta funkcja zamienia je na sekwencje %XX, np. "ó" → "%C3%B3".
 * Bez tego zapytanie o miasto "Kraków" nie zadziałałoby poprawnie.
 *
 * Używamy wbudowanej funkcji cURL curl_easy_escape() zamiast pisać
 * własną implementację – nie ma sensu wyważać otwartych drzwi.
 */
static std::string urlEncode(const std::string& s) {
    CURL* curl = curl_easy_init();        // tworzymy tymczasowy obiekt cURL
    if (!curl) return s;                  // jeśli się nie uda – zwróć oryginał

    char* encoded = curl_easy_escape(curl, s.c_str(), (int)s.size());
    std::string wynik = encoded ? encoded : s; // jeśli kodowanie się udało – użyj wyniku
    if (encoded) curl_free(encoded);      // cURL sam alokuje pamięć – my ją zwalniamy
    curl_easy_cleanup(curl);              // zawsze zwalniamy obiekt cURL
    return wynik;
}

/**
 * @brief Bezpiecznie parsuje JSON – zamienia błąd parsowania na BladPolaczenia.
 *
 * Problem: json::parse() rzuca wyjątek json::parse_error gdy dostanie
 * coś innego niż JSON. Dzieje się tak gdy serwer zwróci stronę HTML
 * (np. przy HTTP 429 serwer wysyła stronę z komunikatem "Too Many Requests").
 *
 * Gdyby ten wyjątek nie był złapany, program by crashował.
 * Ta funkcja go łapie i zamienia na BladPolaczenia który reszta kodu obsługuje.
 *
 * Argument "skad" służy do debugowania – pojawia się w komunikacie błędu
 * żebyśmy wiedzieli przy którym endpoint'cie wystąpił problem.
 */
static json bezpieczneParsowanie(const std::string& raw, const std::string& skad) {
    if (raw.empty())
        throw BladPolaczenia("Pusta odpowiedź serwera (" + skad + ")");
    try {
        return json::parse(raw);
    } catch (const json::parse_error& e) {
        // Pokazujemy pierwsze 120 znaków odpowiedzi żeby wiedzieć co serwer odesłał
        std::string fragment = raw.substr(0, 120);
        throw BladPolaczenia("Błąd parsowania JSON [" + skad + "]: "
                             + std::string(e.what())
                             + " | Odpowiedź: " + fragment);
    }
}

// ══════════════════════════════════════════════════════════════════════════════
// STAŁE KLASY
// ══════════════════════════════════════════════════════════════════════════════

// Definicja stałej zadeklarowanej w .h – musi być w dokładnie jednym pliku .cpp
// Gdyby GIOŚ zmieniło adres API, edytujemy tylko tę linię
const std::string GiosApiClient::BASE_URL =
    "https://api.gios.gov.pl/pjp-api/v1/rest";

// ══════════════════════════════════════════════════════════════════════════════
// METODY POMOCNICZE cURL
// ══════════════════════════════════════════════════════════════════════════════

/**
 * Callback wywoływany przez cURL gdy odbiera dane z serwera.
 *
 * cURL nie odbiera całej odpowiedzi naraz – dzieli ją na kawałki
 * i wywołuje tę funkcję dla każdego kawałka osobno.
 * My po prostu doklejamy każdy kawałek do stringa output.
 *
 * Sygnatura (void*, size_t, size_t, string*) jest narzucona przez
 * API libcurl – musi wyglądać dokładnie tak.
 */
size_t GiosApiClient::callbackZapisu(void* contents, size_t size,
                                      size_t nmemb, std::string* output) {
    size_t total = size * nmemb;  // rzeczywisty rozmiar kawałka
    // static_cast zamienia void* na char* żeby można było dokleić do stringa
    output->append(static_cast<char*>(contents), total);
    return total; // musimy zwrócić ile bajtów przetworzyliśmy – cURL tego wymaga
}

/**
 * Główna funkcja komunikacji z serwerem.
 *
 * Wysyła zapytanie HTTP GET pod podany URL i zwraca treść odpowiedzi.
 * Obsługuje trzy specjalne przypadki:
 * - HTTP 400 → stacja archiwalna (cichy wyjątek)
 * - HTTP 429 → rate limit (czeka 35s i próbuje ponownie, max 3 razy)
 * - inne błędy → rzuca BladPolaczenia
 */
std::string GiosApiClient::wykonajZapytanie(const std::string& url) {
    const int MAX_PROB = 3; // maksymalnie 3 próby (przy rate limicie)

    for (int proba = 1; proba <= MAX_PROB; ++proba) {

        // ── Inicjalizacja cURL ────────────────────────────────────────────────
        CURL* curl = curl_easy_init();
        if (!curl) throw BladPolaczenia("Nie można zainicjować cURL");

        std::string response; // tu będzie zbierana odpowiedź serwera

        // ── Konfiguracja zapytania ────────────────────────────────────────────
        curl_easy_setopt(curl, CURLOPT_URL,            url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION,  callbackZapisu);  // nasza funkcja odbierająca dane
        curl_easy_setopt(curl, CURLOPT_WRITEDATA,      &response);        // gdzie zapisywać
        curl_easy_setopt(curl, CURLOPT_TIMEOUT,        30L);              // max 30 sekund na odpowiedź
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);               // podążaj za przekierowaniami HTTP
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);               // sprawdzaj certyfikat HTTPS

        // ── Nagłówki HTTP ─────────────────────────────────────────────────────
        struct curl_slist* headers = nullptr;
        // Mówimy serwerowi że akceptujemy JSON-LD – bez tego może zwrócić inny format
        headers = curl_slist_append(headers, "Accept: application/ld+json");
        // Identyfikujemy aplikację – niektóre serwery blokują zapytania bez User-Agent
        headers = curl_slist_append(headers, "User-Agent: MonitorPowietrza/2.0");
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

        // ── Wykonanie zapytania ───────────────────────────────────────────────
        CURLcode res = curl_easy_perform(curl); // wysyła zapytanie, czeka na odpowiedź

        long httpCode = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode); // odczytaj kod HTTP

        // Zawsze zwalniamy zasoby – nawet gdy wystąpił błąd
        curl_slist_free_all(headers);
        curl_easy_cleanup(curl);

        // ── Obsługa błędów ────────────────────────────────────────────────────

        // Błąd na poziomie sieci (brak internetu, timeout, błąd DNS)
        if (res != CURLE_OK)
            throw BladPolaczenia(std::string(curl_easy_strerror(res)));

        // HTTP 400 – stacja archiwalna lub nieaktywna
        // Wydzielamy jako osobny wyjątek bo UI obsługuje go inaczej (cicho)
        if (httpCode == 400)
            throw BladBrakuDanych("Stacja/czujnik nie posiada aktywnych danych (HTTP 400).");

        // HTTP 429 – za dużo zapytań (przekroczono limit 2/minutę)
        if (httpCode == 429) {
            if (proba < MAX_PROB) {
                std::cerr << "  [INFO] Rate limit API (429) – czekam 35s (próba "
                          << proba << "/" << MAX_PROB << ")...\n";
                // Zatrzymujemy wątek na 35 sekund i próbujemy od nowa
                std::this_thread::sleep_for(std::chrono::seconds(35));
                continue; // wróć na początek pętli
            }
            throw BladPolaczenia(
                "Przekroczono limit zapytań do API GIOŚ (HTTP 429). "
                "Odczekaj minutę i spróbuj ponownie.");
        }

        // Każdy kod inny niż 200 to nieoczekiwany błąd
        if (httpCode != 200)
            throw BladPolaczenia("Serwer zwrócił kod HTTP "
                                 + std::to_string(httpCode));

        return response; // sukces – zwróć treść odpowiedzi
    }

    // Dotarliśmy tu tylko gdy wszystkie 3 próby się nie powiodły
    throw BladPolaczenia("Nie udało się pobrać danych po " +
                         std::to_string(MAX_PROB) + " próbach.");
}

// ══════════════════════════════════════════════════════════════════════════════
// PARSOWANIE JSON-LD
//
// Nowe API GIOŚ v1 zwraca dane w formacie JSON-LD z polskimi nazwami pól.
// Stare API (wycofane 30.06.2025) używało angielskich nazw jak "stationName".
// Teraz pola nazywają się "Nazwa stacji", "WGS84 φ N" itp.
// ══════════════════════════════════════════════════════════════════════════════

/**
 * Bezpieczne pobieranie wartości double z JSON.
 *
 * API bywa niekonsekwentne – współrzędne geograficzne mogą przyjść
 * jako liczba (50.912) lub jako string ("50.912").
 * Ta funkcja obsługuje oba przypadki.
 */
double GiosApiClient::parseDouble(const json& j, const std::string& key) {
    if (!j.contains(key) || j[key].is_null()) return 0.0; // brak pola → 0

    if (j[key].is_string()) {
        try { return std::stod(j[key].get<std::string>()); } // string → double
        catch (...) { return 0.0; } // nieparsowalna wartość → 0
    }
    return j[key].get<double>(); // już jest liczbą – pobierz bezpośrednio
}

/**
 * Parsuje jeden obiekt JSON-LD stacji na struct Station.
 *
 * j.value("Nazwa stacji", "") oznacza:
 * - weź wartość klucza "Nazwa stacji"
 * - jeśli klucz nie istnieje, zwróć "" jako wartość domyślną
 * Bez wartości domyślnej program by crashował gdy pole nie istnieje.
 */
Station GiosApiClient::parseStacja(const json& j) {
    Station s;
    s.id           = j.value("Identyfikator stacji", 0);   // unikalny numer stacji
    s.kod          = j.value("Kod stacji",           "");  // skrótowy kod np. "DsCzerStraza"
    s.stationName  = j.value("Nazwa stacji",         "");  // pełna nazwa
    s.gegrLat      = parseDouble(j, "WGS84 φ N");          // szerokość geograficzna
    s.gegrLon      = parseDouble(j, "WGS84 λ E");          // długość geograficzna
    s.cityId       = j.value("Identyfikator miasta", 0);
    s.cityName     = j.value("Nazwa miasta",         "");
    s.communeName  = j.value("Gmina",                "");
    s.districtName = j.value("Powiat",               "");
    s.provinceName = j.value("Województwo",          "");
    s.addressStreet= j.value("Ulica",                "");
    return s;
}

/**
 * Parsuje jeden obiekt JSON-LD czujnika na struct Sensor.
 */
Sensor GiosApiClient::parseCzujnik(const json& j) {
    Sensor c;
    c.id           = j.value("Identyfikator stanowiska", 0); // unikalny numer czujnika
    c.stationId    = j.value("Identyfikator stacji",     0); // do jakiej stacji należy
    c.paramName    = j.value("Wskaźnik",                 ""); // np. "pył zawieszony PM10"
    c.paramFormula = j.value("Wskaźnik - wzór",          ""); // np. "PM10"
    c.paramCode    = j.value("Wskaźnik - kod",           ""); // np. "PM10"
    c.idParam      = j.value("Id wskaźnika",             0);
    return c;
}

// ══════════════════════════════════════════════════════════════════════════════
// PAGINACJA STACJI
//
// API nie zwraca wszystkich stacji naraz (jest ich ok. 600 w Polsce).
// Zwraca je "stronicami" po PAGE_SIZE rekordów.
// Musimy pobrać wszystkie strony i skleić wyniki.
// ══════════════════════════════════════════════════════════════════════════════

/**
 * Pobiera jedną stronę wyników z endpointu /station/findAll.
 * Wypełnia też zmienną totalPages informacją ile stron jest łącznie.
 */
std::vector<Station> GiosApiClient::pobierzStronęStacji(int page, int& totalPages) {
    // Budujemy URL z numerem strony i rozmiarem – np. ?page=0&size=100
    std::string url = BASE_URL + "/station/findAll?page=" + std::to_string(page)
                    + "&size=" + std::to_string(PAGE_SIZE);

    json j = bezpieczneParsowanie(wykonajZapytanie(url), "station/findAll");

    // Odczytaj ile stron jest łącznie – potrzebne do pętli w pobierzWszystkieStacje
    if (j.contains("totalPages") && j["totalPages"].is_number())
        totalPages = j["totalPages"].get<int>();
    else
        totalPages = 1; // brak info → zakładamy że jest tylko jedna strona

    // Dane są w tablicy pod kluczem "Lista stacji pomiarowych"
    const std::string KEY = "Lista stacji pomiarowych";
    if (!j.contains(KEY) || !j[KEY].is_array()) return {};

    std::vector<Station> wynik;
    wynik.reserve(j[KEY].size()); // rezerwujemy pamięć z góry – unikamy realokacji
    for (const auto& item : j[KEY]) {
        try { wynik.push_back(parseStacja(item)); }
        catch (...) { /* pomiń uszkodzony rekord, parsuj resztę */ }
    }
    return wynik;
}

// ══════════════════════════════════════════════════════════════════════════════
// PUBLICZNE METODY API
// ══════════════════════════════════════════════════════════════════════════════

/**
 * Pobiera wszystkie stacje w Polsce – obsługuje paginację automatycznie.
 *
 * Algorytm:
 * 1. Pobierz stronę 0, dowiedz się ile jest stron łącznie
 * 2. Pobierz pozostałe strony w pętli
 * 3. Sklej wszystko w jeden wektor
 */
std::vector<Station> GiosApiClient::pobierzWszystkieStacje() {
    int totalPages = 1;
    // Pobierz pierwszą stronę – totalPages zostanie wypełniony przez referencję
    std::vector<Station> wszystkie = pobierzStronęStacji(0, totalPages);

    // Pobierz pozostałe strony (jeśli są)
    for (int p = 1; p < totalPages; ++p) {
        int tmp = totalPages;
        auto strona = pobierzStronęStacji(p, tmp);
        // insert na końcu – doklejamy kolejną stronę do wyników
        wszystkie.insert(wszystkie.end(), strona.begin(), strona.end());
    }
    return wszystkie;
}

/**
 * Pobiera stacje z konkretnego miasta.
 *
 * Nie ma osobnego endpointu do filtrowania po mieście,
 * więc pobieramy wszystkie i filtrujemy lokalnie.
 * Porównanie jest case-insensitive dzięki toLower.
 */
std::vector<Station> GiosApiClient::pobierzStacjeWMiescie(const std::string& miasto) {
    auto wszystkie = pobierzWszystkieStacje();

    // Lambda zamieniająca string na małe litery
    auto toLower = [](std::string s) {
        std::transform(s.begin(), s.end(), s.begin(),
                       [](unsigned char c){ return std::tolower(c); });
        return s;
    };

    std::string szukana = toLower(miasto);
    std::vector<Station> wynik;

    for (const auto& s : wszystkie)
        // find() zwraca npos gdy nie znajdzie – npos to "brak wyniku"
        if (toLower(s.cityName).find(szukana) != std::string::npos)
            wynik.push_back(s);

    return wynik;
}

/**
 * Pobiera czujniki dla danej stacji.
 * Wyniki też są stronicowane więc dodajemy page=0&size=100.
 */
std::vector<Sensor> GiosApiClient::pobierzCzujniki(int stationId) {
    std::string url = BASE_URL + "/station/sensors/" + std::to_string(stationId)
                    + "?page=0&size=" + std::to_string(PAGE_SIZE);
    json j = bezpieczneParsowanie(wykonajZapytanie(url), "station/sensors");

    // Dane czujników są pod tym kluczem w JSON-LD
    const std::string KEY = "Lista stanowisk pomiarowych dla podanej stacji";
    if (!j.contains(KEY) || !j[KEY].is_array()) return {};

    std::vector<Sensor> czujniki;
    for (const auto& item : j[KEY]) {
        try { czujniki.push_back(parseCzujnik(item)); }
        catch (...) {}
    }
    return czujniki;
}

/**
 * Pobiera dane pomiarowe z czujnika.
 *
 * API może zwrócić dane pod różnymi kluczami w zależności od wersji:
 * - nowe API: "Lista danych pomiarowych", daty jako "Data", wartości jako "Wartość"
 * - stare API: "values", daty jako "date", wartości jako "value"
 * Obsługujemy oba formaty żeby być odporni na zmiany API.
 */
MeasurementData GiosApiClient::pobierzPomiary(int sensorId) {
    std::string url = BASE_URL + "/data/getData/" + std::to_string(sensorId);
    json j = bezpieczneParsowanie(wykonajZapytanie(url), "data/getData");

    MeasurementData md;
    md.sensorId = sensorId;

    // Klucz parametru – może być "Klucz" lub "key"
    if      (j.contains("Klucz") && j["Klucz"].is_string())
        md.key = j["Klucz"].get<std::string>();
    else if (j.contains("key") && j["key"].is_string())
        md.key = j["key"].get<std::string>();

    // Znajdź tablicę z pomiarami – różne klucze w różnych wersjach API
    const char* tabKey = nullptr;
    if      (j.contains("Lista danych pomiarowych") && j["Lista danych pomiarowych"].is_array())
        tabKey = "Lista danych pomiarowych";
    else if (j.contains("values") && j["values"].is_array())
        tabKey = "values";

    if (!tabKey) return md; // brak danych – zwróć pusty obiekt

    for (const auto& v : j[tabKey]) {
        try {
            MeasurementValue mv;

            // Data pomiaru – może być "Data" lub "date"
            if      (v.contains("Data")  && v["Data"].is_string())
                mv.date = v["Data"].get<std::string>();
            else if (v.contains("date")  && v["date"].is_string())
                mv.date = v["date"].get<std::string>();

            // Lambda do bezpiecznego parsowania wartości pomiaru
            // Wartość może być null (brak pomiaru), stringiem lub liczbą
            auto parseVal = [&](const std::string& key) -> std::optional<double> {
                if (!v.contains(key) || v[key].is_null()) return std::nullopt;
                if (v[key].is_string()) {
                    try { return std::stod(v[key].get<std::string>()); }
                    catch (...) { return std::nullopt; }
                }
                if (v[key].is_number()) return v[key].get<double>();
                return std::nullopt;
            };

            // Wartość pomiaru – może być "Wartość" lub "value"
            if      (v.contains("Wartość")) mv.value = parseVal("Wartość");
            else if (v.contains("value"))   mv.value = parseVal("value");

            md.values.push_back(mv);
        } catch (...) {} // pomiń uszkodzony rekord
    }
    return md;
}

// ══════════════════════════════════════════════════════════════════════════════
// WIELOWĄTKOWE POBIERANIE POMIARÓW
// ══════════════════════════════════════════════════════════════════════════════

/**
 * Pobiera pomiary z wielu czujników równolegle używając std::async.
 *
 * std::async uruchamia funkcję w osobnym wątku i zwraca std::future –
 * obiekt który "w przyszłości" będzie zawierał wynik.
 * Gdy wywołamy fut.get(), program czeka aż wątek skończy i zwraca wynik.
 *
 * Efekt: zamiast N zapytań jeden po drugim (N × czas),
 * wszystkie lecą jednocześnie (≈ 1 × czas).
 */
std::map<int, MeasurementData> GiosApiClient::pobierzPomiaryConcurrent(
    const std::vector<int>& sensorIds)
{
    // Uruchamiamy wątek dla każdego czujnika i zapisujemy future
    std::map<int, std::future<MeasurementData>> futures;
    for (int id : sensorIds) {
        // std::launch::async gwarantuje że wątek startuje od razu
        // [this, id] – przechwytujemy wskaźnik na obiekt i wartość id
        futures[id] = std::async(std::launch::async,
            [this, id]() { return pobierzPomiary(id); });
    }

    // Zbieramy wyniki – fut.get() czeka aż dany wątek skończy
    std::map<int, MeasurementData> wyniki;
    for (auto& [id, fut] : futures) {
        try {
            wyniki[id] = fut.get(); // pobierz wynik wątku
        } catch (const std::exception& e) {
            // Jeden czujnik z błędem nie psuje reszty – logujemy i idziemy dalej
            std::cerr << "  [WARN] Błąd pobierania czujnika " << id
                      << ": " << e.what() << "\n";
        }
    }
    return wyniki;
}
