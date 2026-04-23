#pragma once

// ── Biblioteki Qt – widgety GUI ───────────────────────────────────────────────
#include <QMainWindow>   // Bazowa klasa głównego okna aplikacji
#include <QTableWidget>  // Tabela z wierszami i kolumnami
#include <QLineEdit>     // Jednowierszowe pole tekstowe (wyszukiwarka)
#include <QPushButton>   // Przycisk
#include <QLabel>        // Etykieta tekstowa
#include <QComboBox>     // Lista rozwijana (filtr zakresu)
#include <QProgressBar>  // Pasek postępu (spinner podczas pobierania)
#include <QTextEdit>     // Wielowierszowe pole tekstowe (analiza)
#include <QThread>       // Bazowa klasa wątku – ApiFetcher dziedziczy stąd
#include <QFrame>        // Ramka – używana jako baza dla kafelków StatTile

// ── Standardowe biblioteki ────────────────────────────────────────────────────
#include <vector> // std::vector – listy stacji/czujników

// ── Własne klasy projektu ─────────────────────────────────────────────────────
#include "api/GiosApiClient.h"    // Komunikacja z API GIOŚ
#include "database/JsonDatabase.h" // Lokalna baza danych
#include "models/Measurement.h"   // MeasurementData – dane pomiarowe
#include "gui/ChartWidget.h"      // Widget wykresu liniowego

/**
 * @file MainWindow.h
 * @brief Główne okno aplikacji – układ dashboard z kafelkami
 */

// ══════════════════════════════════════════════════════════════════════════════
// KLASA ApiFetcher – WĄTEK ROBOCZY
//
// Wzorzec projektowy: Worker Thread
// Pobieranie danych z internetu trwa kilka sekund. Gdyby odbywało się
// w głównym wątku GUI, okno "zamarzłoby" na ten czas.
// ApiFetcher wykonuje zapytania HTTP w osobnym wątku –
// GUI pozostaje responsywne i użytkownik widzi spinner.
// Wyniki przesyłane są do GUI przez sygnały Qt (thread-safe).
// ══════════════════════════════════════════════════════════════════════════════

/**
 * @brief Wątek roboczy wykonujący zapytania do API GIOŚ w tle.
 */
class ApiFetcher : public QThread {
    Q_OBJECT // makro Qt wymagane dla klas używających sygnałów/slotów
public:
    /// Rodzaj zadania do wykonania w wątku
    enum class Zadanie {
        StacjeWszystkie, ///< Pobierz wszystkie stacje w Polsce
        StacjeMiasto,    ///< Pobierz stacje w podanym mieście
        Czujniki,        ///< Pobierz czujniki wybranej stacji
        Pomiary          ///< Pobierz dane pomiarowe wybranego czujnika
    };

    explicit ApiFetcher(GiosApiClient& api, QObject* parent = nullptr);

    /**
     * @brief Ustaw zadanie przed uruchomieniem wątku.
     * @param z     Rodzaj zadania
     * @param param Dodatkowy parametr tekstowy (np. nazwa miasta)
     * @param id    Dodatkowy parametr liczbowy (np. ID stacji/czujnika)
     */
    void ustawZadanie(Zadanie z, const QString& param = "", int id = 0);

// signals: – specjalny blok Qt dla sygnałów
// Sygnały to metody które EMITUJEMY gdy mamy wynik
// Qt automatycznie wywołuje podłączone sloty w odpowiednim wątku
signals:
    void gotowe_stacje(const std::vector<Station>& stacje);    ///< Stacje pobrane
    void gotowe_czujniki(const std::vector<Sensor>& czujniki); ///< Czujniki pobrane
    void gotowe_pomiary(const MeasurementData& dane);          ///< Pomiary pobrane
    void blad(const QString& komunikat);                       ///< Błąd połączenia
    void brakDanych(const QString& komunikat);                 ///< HTTP 400 – stacja archiwalna

protected:
    /**
     * @brief Metoda wykonywana w osobnym wątku po wywołaniu start().
     *
     * Qt wywołuje run() w nowym wątku systemowym.
     * Po zakończeniu zadania emituje odpowiedni sygnał.
     * Override = nadpisujemy metodę z klasy bazowej QThread.
     */
    void run() override;

private:
    GiosApiClient& m_api;     ///< Referencja do klienta API (wstrzyknięta przez konstruktor)
    Zadanie  m_zadanie = Zadanie::StacjeWszystkie;
    QString  m_param;         ///< Np. nazwa miasta dla StacjeMiasto
    int      m_id = 0;        ///< Np. ID stacji dla Czujniki
};

// ══════════════════════════════════════════════════════════════════════════════
// KLASA StatTile – KAFELEK STATYSTYKI
//
// Jeden kafelek dashboardu wyświetlający jedną statystykę (min/max/śr/trend).
// Dziedziczy z QFrame żeby mieć możliwość stylowania ramki przez CSS.
// ══════════════════════════════════════════════════════════════════════════════

/**
 * @brief Kafelek wyświetlający jedną statystykę na dashboardzie.
 *
 * Wygląda tak:
 * ┌─────────────────────┐
 * │ 🔻  MINIMUM         │
 * │ 2.4                 │
 * │ μg/m³               │
 * │ 2025-04-22 06:00    │
 * └─────────────────────┘
 */
class StatTile : public QFrame {
    Q_OBJECT
public:
    /**
     * @brief Konstruktor – tworzy układ kafelka
     * @param ikona    Emotka/ikona np. "🔻"
     * @param etykieta Nazwa statystyki np. "Minimum"
     */
    explicit StatTile(const QString& ikona, const QString& etykieta,
                      QWidget* parent = nullptr);

    void setValue(const QString& wartosc);  ///< Ustaw główną wartość np. "2.4"
    void setUnit(const QString& jednostka); ///< Ustaw jednostkę np. "μg/m³"
    void setSub(const QString& sub);        ///< Ustaw podpis np. datę min/max
    void reset();                           ///< Przywróć stan "—" (brak danych)

private:
    QLabel* m_ikonaLabel;
    QLabel* m_etykietaLabel;
    QLabel* m_wartoscLabel;
    QLabel* m_jednostkaLabel;
    QLabel* m_subLabel;
};

// ══════════════════════════════════════════════════════════════════════════════
// KLASA MainWindow – GŁÓWNE OKNO APLIKACJI
//
// Wzorzec projektowy: Dependency Injection
// GiosApiClient i JsonDatabase są wstrzykiwane przez konstruktor.
// MainWindow nie tworzy tych obiektów sam – dostaje gotowe referencje.
// Zaleta: łatwe testowanie (można podać mock zamiast prawdziwego API).
// ══════════════════════════════════════════════════════════════════════════════

/**
 * @brief Główne okno aplikacji z układem dashboard.
 *
 * Układ podzielony na dwa obszary:
 *
 * LEWY SIDEBAR (stała szerokość 260px):
 *  - Pole wyszukiwania + przyciski "Szukaj" i "Z bazy"
 *  - Tabela stacji pomiarowych
 *  - Etykieta wybranej stacji
 *  - Tabela czujników
 *  - Przyciski "Pobierz dane" i "Zapisz"
 *
 * PRAWY DASHBOARD (reszta szerokości):
 *  - 4 kafelki statystyk: MIN, MAX, ŚREDNIA, TREND
 *  - Duży wykres liniowy (ChartWidget)
 *  - Dolny pasek: info o stacji/czujniku + filtr zakresu
 */
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    /**
     * @brief Konstruktor – wstrzykuje zależności i buduje cały interfejs.
     * @param api  Klient API GIOŚ (Dependency Injection)
     * @param baza Lokalna baza danych (Dependency Injection)
     */
    explicit MainWindow(GiosApiClient& api, JsonDatabase& baza,
                        QWidget* parent = nullptr);

// private slots: – sloty to metody wywoływane przez sygnały Qt
// Każdy slot odpowiada na jakieś zdarzenie (klik, dane z wątku, błąd)
private slots:
    // ── Sloty użytkownika (akcje) ─────────────────────────────────────────────
    void szukajStacje();           ///< Kliknięto "Szukaj" – uruchom wątek
    void wczytajZBazy();           ///< Kliknięto "Z bazy" – wczytaj lokalnie
    void pobierzPomiary();         ///< Kliknięto "Pobierz dane" – uruchom wątek
    void zapiszPomiary();          ///< Kliknięto "Zapisz" – zapisz do bazy
    void onFiltrChanged(int idx);  ///< Zmieniono filtr zakresu – odśwież wykres

    // ── Sloty tabel (wybór z listy) ───────────────────────────────────────────
    void onStacjaKliknieta(int row, int col);  ///< Kliknięto wiersz w tabeli stacji
    void onCzujnikKlikniety(int row, int col); ///< Kliknięto wiersz w tabeli czujników

    // ── Sloty wątku roboczego (wyniki z ApiFetcher) ───────────────────────────
    void onGotowe_stacje(const std::vector<Station>& stacje);    ///< Wątek pobrał stacje
    void onGotowe_czujniki(const std::vector<Sensor>& czujniki); ///< Wątek pobrał czujniki
    void onGotowe_pomiary(const MeasurementData& dane);          ///< Wątek pobrał pomiary
    void onBlad(const QString& msg);      ///< Wątek zgłosił błąd połączenia
    void onBrakDanych(const QString& msg); ///< Wątek zgłosił brak danych (HTTP 400)

private:
    // ── Wstrzyknięte zależności ───────────────────────────────────────────────
    GiosApiClient& m_api;   ///< Klient API – do pobierania danych z GIOŚ
    JsonDatabase&  m_baza;  ///< Baza danych – do zapisu/odczytu lokalnego
    ApiFetcher*    m_worker; ///< Wątek roboczy – jeden współdzielony przez całą sesję

    // ── Stan aplikacji ────────────────────────────────────────────────────────
    std::vector<Station> m_stacje;      ///< Aktualnie załadowana lista stacji
    std::vector<Sensor>  m_czujniki;    ///< Czujniki aktualnie wybranej stacji
    MeasurementData      m_pomiary;     ///< Ostatnio pobrane dane pomiarowe
    Station              m_wybranaStacja;  ///< Aktualnie wybrana stacja
    Sensor               m_wybranyCzujnik; ///< Aktualnie wybrany czujnik

    // ── Widgety nagłówka ──────────────────────────────────────────────────────
    QLabel*       m_statusLabel;  ///< Tekst statusu w górnym pasku
    QProgressBar* m_progressBar;  ///< Animowany spinner podczas pobierania

    // ── Widgety sidebaru – wyszukiwanie ───────────────────────────────────────
    QLineEdit*    m_szukanieEdit;     ///< Pole "Wpisz miasto..."
    QPushButton*  m_szukajBtn;        ///< Przycisk "Szukaj"
    QPushButton*  m_bazaBtn;          ///< Przycisk "Z bazy"
    QLabel*       m_stacjeCountLabel; ///< "10 stacji" pod polem wyszukiwania

    // ── Widgety sidebaru – listy ──────────────────────────────────────────────
    QTableWidget* m_stacjeTable;    ///< Tabela z listą stacji
    QTableWidget* m_czujnikiTable;  ///< Tabela z listą czujników
    QLabel*       m_sideStacjaLabel; ///< Nazwa wybranej stacji w sidebarze

    // ── Widgety sidebaru – przyciski akcji ────────────────────────────────────
    QPushButton*  m_pobierzBtn; ///< "Pobierz dane pomiarowe" (disabled dopóki nie wybrano czujnika)
    QPushButton*  m_zapiszBtn;  ///< "Zapisz do bazy" (disabled dopóki nie pobrano danych)

    // ── Widgety dashboardu – kafelki statystyk ────────────────────────────────
    StatTile* m_tileMin;     ///< Kafelek "Minimum"
    StatTile* m_tileMax;     ///< Kafelek "Maksimum"
    StatTile* m_tileSrednia; ///< Kafelek "Średnia"
    StatTile* m_tileTrend;   ///< Kafelek "Trend"

    // ── Widgety dashboardu – wykres ───────────────────────────────────────────
    ChartWidget* m_chart;          ///< Widget rysujący wykres
    QLabel*      m_chartTitleLabel; ///< Tytuł nad wykresem (nazwa parametru + stacja)

    // ── Widgety dolnego paska ─────────────────────────────────────────────────
    QLabel*    m_infoStacjaLabel;  ///< Nazwa stacji w dolnym pasku
    QLabel*    m_infoCzujnikLabel; ///< Symbol czujnika w dolnym pasku
    QLabel*    m_infoRekordyLabel; ///< Liczba pobranych rekordów
    QComboBox* m_filtrCombo;       ///< Lista "Ostatnie 24h / 48h / 72h / Wszystkie"

    // ── Metody budujące layout ────────────────────────────────────────────────
    // Każda tworzy jeden obszar GUI i zwraca go jako QWidget*
    // Wywoływane raz w konstruktorze
    QWidget* budujNaglowek();      ///< Górny pasek z tytułem i statusem
    QWidget* budujSidebar();       ///< Lewy panel z wyszukiwarką i tabelami
    QWidget* budujDashboard();     ///< Prawy obszar główny
    QWidget* budujKafelkiStat();   ///< Rząd 4 kafelków statystyk
    QWidget* budujDolnyPasek();    ///< Dolny pasek informacyjny

    // ── Metody pomocnicze ─────────────────────────────────────────────────────
    void wypelnijTabeleSstacji(const std::vector<Station>& s);   ///< Wpisz stacje do tabeli
    void wypelnijTabeleCzujnikow(const std::vector<Sensor>& c);  ///< Wpisz czujniki do tabeli
    void odswiezKafelki();  ///< Przelicz statystyki i zaktualizuj kafelki
    void setBusy(bool busy, const QString& msg = ""); ///< Włącz/wyłącz spinner i przyciski
    void setStatus(const QString& msg, const QString& kolor = "#f0d0d0"); ///< Ustaw tekst statusu
};
