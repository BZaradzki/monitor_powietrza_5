#include "ConsoleUI.h"
#include "../analysis/DataAnalyzer.h"
#include "../chart/ConsoleChart.h"
#include <iostream>
#include <iomanip>
#include <limits>
#include <algorithm>

ConsoleUI::ConsoleUI(GiosApiClient& api, JsonDatabase& baza)
    : m_api(api), m_baza(baza) {}

// ── Helpers ──────────────────────────────────────────────────────────────

void ConsoleUI::separator() {
    std::cout << "  " << std::string(62, '-') << "\n";
}

void ConsoleUI::naglowek(const std::string& tytul) {
    std::string linia(62, '=');
    std::cout << "\n  " << linia << "\n";
    int pad = (62 - (int)tytul.size()) / 2;
    std::cout << std::string(std::max(0, pad + 2), ' ') << tytul << "\n";
    std::cout << "  " << linia << "\n\n";
}

void ConsoleUI::wyczysc() {
#ifdef _WIN32
    std::system("cls");
#else
    std::system("clear");
#endif
}

void ConsoleUI::poczekajNaEnter() {
    std::cout << "\n  [Naciśnij ENTER, aby kontynuować...]";
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    std::cin.get();
}

int ConsoleUI::pobierzInt(const std::string& kom) {
    int val;
    while (true) {
        std::cout << kom;
        if (std::cin >> val) {
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            return val;
        }
        std::cin.clear();
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        std::cout << "  [!] Podaj liczbę całkowitą.\n";
    }
}

std::string ConsoleUI::pobierzString(const std::string& kom) {
    std::cout << kom;
    std::string s;
    std::getline(std::cin, s);
    return s;
}

bool ConsoleUI::pytajTakNie(const std::string& kom) {
    std::cout << kom;
    std::string odp;
    std::getline(std::cin, odp);
    return !odp.empty() && (odp[0] == 't' || odp[0] == 'T');
}

// ── Wyświetlanie list ──────────────────────────────────────────────────────

void ConsoleUI::drukujStacje(const std::vector<Station>& stacje) {
    std::cout << std::left
              << "  " << std::setw(6)  << "ID"
              << std::setw(36) << "Nazwa stacji"
              << std::setw(18) << "Miasto"
              << "Województwo\n";
    separator();
    for (const auto& s : stacje) {
        std::string nazwa = s.stationName;
        if ((int)nazwa.size() > 34) nazwa = nazwa.substr(0, 33) + "…";
        std::string miasto = s.cityName;
        if ((int)miasto.size() > 16) miasto = miasto.substr(0, 15) + "…";
        std::cout << "  " << std::setw(4)  << s.id
                  << "  " << std::setw(34) << nazwa
                  << "  " << std::setw(16) << miasto
                  << "  " << s.provinceName << "\n";
    }
}

void ConsoleUI::drukujCzujniki(const std::vector<Sensor>& czujniki) {
    std::cout << std::left
              << "  " << std::setw(8) << "ID"
              << std::setw(16) << "Symbol"
              << "Nazwa parametru\n";
    separator();
    for (const auto& c : czujniki) {
        std::cout << "  " << std::setw(6)  << c.id
                  << "  " << std::setw(14) << c.paramFormula
                  << "  " << c.paramName << "\n";
    }
}

// ── Uruchomienie ──────────────────────────────────────────────────────────

void ConsoleUI::uruchom() {
    wyczysc();
    naglowek("Monitor Jakości Powietrza v2.0");
    std::cout << "  Dane: GIOŚ – Główny Inspektorat Ochrony Środowiska\n"
              << "  API:  https://api.gios.gov.pl/pjp-api/v1/rest\n\n";
    menuGlowne();
}

// ── Menu główne ───────────────────────────────────────────────────────────

void ConsoleUI::menuGlowne() {
    while (true) {
        separator();
        std::cout << "  MENU GŁÓWNE\n";
        separator();
        std::cout << "  1. Wyszukaj stacje pomiarowe\n"
                  << "  0. Wyjście\n";
        separator();
        int w = pobierzInt("  Wybór: ");
        if (w == 1) menuWybierzStacje();
        else if (w == 0) { std::cout << "\n  Do widzenia!\n\n"; return; }
        else std::cout << "  [!] Nieznana opcja.\n";
    }
}

// ── Wyszukiwanie stacji ───────────────────────────────────────────────────

void ConsoleUI::menuWybierzStacje() {
    separator();
    std::cout << "  WYSZUKIWANIE STACJI\n";
    separator();
    std::cout << "  1. Wszystkie stacje w Polsce\n"
              << "  2. Stacje w wybranym mieście\n"
              << "  3. Wczytaj stacje z lokalnej bazy\n"
              << "  0. Powrót\n";
    separator();
    int w = pobierzInt("  Wybór: ");
    if (w == 0) return;

    std::vector<Station> stacje;

    if (w == 3) {
        stacje = m_baza.wczytajStacje();
        if (stacje.empty()) {
            std::cout << "  [!] Brak stacji w bazie. Pobierz je najpierw z internetu.\n";
            poczekajNaEnter();
            return;
        }
        std::cout << "  [✓] Wczytano " << stacje.size() << " stacji z bazy lokalnej.\n";
    } else {
        // Pobieranie z internetu
        std::cout << "\n  [*] Łączenie z serwerem GIOŚ...\n";
        try {
            if (w == 1) {
                stacje = m_api.pobierzWszystkieStacje();
            } else if (w == 2) {
                std::string miasto = pobierzString("  Podaj nazwę miasta: ");
                stacje = m_api.pobierzStacjeWMiescie(miasto);
            }

            if (stacje.empty()) {
                std::cout << "  [!] Nie znaleziono żadnych stacji.\n";
                poczekajNaEnter();
                return;
            }
            std::cout << "  [✓] Pobrano " << stacje.size() << " stacji.\n";

            if (pytajTakNie("  Zapisać do lokalnej bazy? (t/n): "))
                m_baza.zapiszStacje(stacje);

        } catch (const BladPolaczenia& e) {
            std::cout << "\n  [BŁĄD] " << e.what() << "\n"
                      << "  Brak połączenia lub serwis GIOŚ jest niedostępny.\n";

            auto lokalne = m_baza.wczytajStacje();
            if (!lokalne.empty() &&
                pytajTakNie("  Znaleziono " + std::to_string(lokalne.size()) +
                             " stacji w bazie lokalnej. Użyć? (t/n): ")) {
                stacje = lokalne;
            } else {
                poczekajNaEnter();
                return;
            }
        }
    }

    menuStacje(stacje);
}

// ── Lista stacji → wybór ──────────────────────────────────────────────────

void ConsoleUI::menuStacje(const std::vector<Station>& stacje) {
    while (true) {
        wyczysc();
        naglowek("Lista stacji pomiarowych (" + std::to_string(stacje.size()) + ")");
        drukujStacje(stacje);

        int id = pobierzInt("\n  Podaj ID stacji (0 = powrót): ");
        if (id == 0) return;

        auto it = std::find_if(stacje.begin(), stacje.end(),
                               [id](const Station& s){ return s.id == id; });
        if (it == stacje.end())
            std::cout << "  [!] Brak stacji o ID=" << id << "\n";
        else
            menuCzujniki(*it);
    }
}

// ── Czujniki stacji ───────────────────────────────────────────────────────

void ConsoleUI::menuCzujniki(const Station& stacja) {
    wyczysc();
    naglowek("Czujniki: " + stacja.stationName);
    std::cout << "  Lokalizacja : " << stacja.cityName;
    if (!stacja.addressStreet.empty())
        std::cout << ", " << stacja.addressStreet;
    std::cout << "\n  Województwo : " << stacja.provinceName << "\n\n";

    std::vector<Sensor> czujniki;

    // Sprawdź lokalną bazę
    auto lok = m_baza.wczytajCzujniki(stacja.id);
    if (!lok.empty() &&
        pytajTakNie("  Znaleziono " + std::to_string(lok.size()) +
                     " czujników w bazie. Użyć danych lokalnych? (t/n): ")) {
        czujniki = lok;
    } else {
        std::cout << "  [*] Pobieranie czujników (stacja ID=" << stacja.id << ")...\n";
        try {
            czujniki = m_api.pobierzCzujniki(stacja.id);
            if (czujniki.empty()) {
                std::cout << "  [!] Stacja nie posiada czujników.\n";
                poczekajNaEnter();
                return;
            }
            m_baza.zapiszCzujniki(stacja.id, czujniki);
            std::cout << "  [✓] Pobrano " << czujniki.size() << " czujników.\n\n";
        } catch (const BladBrakuDanych&) {
            std::cout << "  [!] Ta stacja jest archiwalna lub nie posiada aktywnych danych.\n";
            poczekajNaEnter();
            return;
        } catch (const BladPolaczenia& e) {
            std::cout << "\n  [BŁĄD] " << e.what() << "\n";
            poczekajNaEnter();
            return;
        }
    }

    drukujCzujniki(czujniki);

    int id = pobierzInt("\n  Podaj ID czujnika (0 = powrót): ");
    if (id == 0) return;

    auto it = std::find_if(czujniki.begin(), czujniki.end(),
                           [id](const Sensor& c){ return c.id == id; });
    if (it == czujniki.end()) {
        std::cout << "  [!] Brak czujnika o ID=" << id << "\n";
        poczekajNaEnter();
        return;
    }

    // ── Pobieranie pomiarów (z obsługą fallback na bazę) ──────────────
    MeasurementData dane;
    bool maDane = false;

    auto lokP = m_baza.wczytajPomiary(it->id);
    if (lokP.has_value() &&
        pytajTakNie("\n  Znaleziono pomiary w bazie. Użyć danych lokalnych? (t/n): ")) {
        dane   = lokP.value();
        maDane = true;
    }

    if (!maDane) {
        std::cout << "  [*] Pobieranie pomiarów (czujnik ID=" << it->id << ")...\n";
        try {
            dane   = m_api.pobierzPomiary(it->id);
            maDane = true;
            std::cout << "  [✓] Pobrano " << dane.values.size() << " rekordów.\n";
            if (pytajTakNie("  Zapisać do lokalnej bazy? (t/n): "))
                m_baza.zapiszPomiary(dane);
        } catch (const BladBrakuDanych&) {
            std::cout << "  [!] Ten czujnik nie posiada aktywnych danych pomiarowych.\n";
            poczekajNaEnter();
            return;
        } catch (const BladPolaczenia& e) {
            std::cout << "\n  [BŁĄD] " << e.what() << "\n";
            if (lokP.has_value()) {
                std::cout << "  Używam danych z lokalnej bazy.\n";
                dane   = lokP.value();
                maDane = true;
            } else {
                std::cout << "  Brak danych lokalnych.\n";
                poczekajNaEnter();
                return;
            }
        }
    }

    if (maDane) menuPomiary(stacja, *it, dane);
}

// ── Pomiary: wykres + analiza ─────────────────────────────────────────────

void ConsoleUI::menuPomiary(const Station& stacja, const Sensor& czujnik,
                             const MeasurementData& dane) {
    while (true) {
        wyczysc();
        naglowek(czujnik.paramName + " (" + czujnik.paramFormula + ")");
        std::cout << "  Stacja  : " << stacja.stationName << "\n"
                  << "  Czujnik : ID=" << czujnik.id
                  << "  |  Rekordów: " << dane.values.size() << "\n\n";

        separator();
        std::cout << "  1. Wykres (ostatnie 48 pomiarów)\n"
                  << "  2. Wykres (własny zakres dat)\n"
                  << "  3. Analiza statystyczna\n"
                  << "  4. Tabela surowych danych\n"
                  << "  0. Powrót\n";
        separator();

        int w = pobierzInt("  Wybór: ");
        if (w == 0) return;

        if (w == 1) {
            wyczysc();
            ConsoleChart::rysuj(dane,
                stacja.stationName + " – " + czujnik.paramFormula, 48);
            poczekajNaEnter();

        } else if (w == 2) {
            std::string od  = pobierzString("  Data od (YYYY-MM-DD HH:MM:SS): ");
            std::string do_ = pobierzString("  Data do  (YYYY-MM-DD HH:MM:SS): ");
            auto zakres = DataAnalyzer::filtrujZakres(dane, od, do_);
            wyczysc();
            if (zakres.values.empty())
                std::cout << "  [!] Brak danych w podanym zakresie.\n";
            else
                ConsoleChart::rysuj(zakres,
                    stacja.stationName + " – " + czujnik.paramFormula + " [filtr]");
            poczekajNaEnter();

        } else if (w == 3) {
            wyczysc();
            naglowek("Analiza: " + czujnik.paramFormula);
            auto wynik = DataAnalyzer::analizuj(dane);
            double braki = DataAnalyzer::procentBrakow(dane);
            if (!wynik) {
                std::cout << "  [!] Brak danych do analizy.\n";
            } else {
                const auto& r = *wynik;
                std::cout << std::fixed << std::setprecision(2);
                std::cout << "  Ważnych pomiarów    : " << r.liczbaWartosci << "\n"
                          << "  Brakujących (null)  : "
                          << std::setprecision(1) << braki << "%\n\n"
                          << "  Wartość minimalna   : "
                          << std::setprecision(2) << r.minimum
                          << "  μg/m³  [" << r.dataMinimum << "]\n"
                          << "  Wartość maksymalna  : " << r.maximum
                          << "  μg/m³  [" << r.dataMaximum << "]\n"
                          << "  Wartość średnia     : " << r.srednia << "  μg/m³\n\n"
                          << "  Trend               : " << r.opisTrendu
                          << "  (wsp. regresji: " << r.trend << ")\n";
            }
            poczekajNaEnter();

        } else if (w == 4) {
            wyczysc();
            naglowek("Surowe dane: " + czujnik.paramFormula);
            std::cout << "  " << std::left
                      << std::setw(22) << "Data i czas"
                      << "Wartość [μg/m³]\n";
            separator();
            for (const auto& mv : dane.values) {
                std::cout << "  " << std::setw(22) << mv.date;
                if (mv.value.has_value())
                    std::cout << std::fixed << std::setprecision(2)
                              << mv.value.value();
                else
                    std::cout << "  — brak pomiaru —";
                std::cout << "\n";
            }
            poczekajNaEnter();
        }
    }
}
