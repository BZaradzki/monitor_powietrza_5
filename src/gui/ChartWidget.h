#pragma once

// ── Biblioteki Qt ─────────────────────────────────────────────────────────────
#include <QWidget> // Bazowa klasa dla wszystkich widgetów Qt

// ── Własne modele ─────────────────────────────────────────────────────────────
#include "models/Measurement.h" // MeasurementData – dane do narysowania

/**
 * @file ChartWidget.h
 * @brief Widget rysujący wykres liniowy pomiarów (wersja GUI)
 */

/**
 * @brief Własny widget Qt rysujący wykres liniowy danych pomiarowych.
 *
 * Dziedziczy z QWidget i nadpisuje paintEvent() – Qt wywołuje tę metodę
 * za każdym razem gdy widget musi się przerysować (np. po zmianie danych,
 * po zmianie rozmiaru okna, po odkryciu przez inne okno).
 *
 * Używany w wersji GUI (monitor_gui.exe).
 * Wersja konsolowa (monitor.exe) używa zamiast tego ConsoleChart z ASCII.
 *
 * Wykres rysowany jest przez QPainter – klasa Qt do rysowania 2D.
 * Rysujemy: siatkę pomocniczą, wypełnienie pod linią (gradient),
 * linię łączącą punkty, same punkty (kółka) i etykiety osi.
 */
class ChartWidget : public QWidget {
    // Q_OBJECT – makro Qt wymagane dla każdej klasy używającej sygnałów/slotów
    // lub dziedziczącej z QObject (QWidget dziedziczy z QObject)
    Q_OBJECT

public:
    /**
     * @brief Konstruktor – ustawia minimalny rozmiar i styl tła
     * @param parent Rodzic widgetu w hierarchii Qt (może być nullptr)
     */
    explicit ChartWidget(QWidget* parent = nullptr);

    /**
     * @brief Ustawia nowe dane do wyświetlenia i wymusza przerysowanie.
     *
     * Po wywołaniu Qt automatycznie wywoła paintEvent() żeby odświeżyć wykres.
     * Wywołanie update() planuje przerysowanie – nie dzieje się od razu,
     * tylko przy następnym przejściu pętli zdarzeń Qt.
     *
     * @param dane   Dane pomiarowe z czujnika
     * @param maxPkt Ile ostatnich punktów pokazać. 0 = pokaż wszystkie.
     *               Np. 48 = ostatnie 48 pomiarów (2 doby przy pomiarach co godzinę)
     */
    void setDane(const MeasurementData& dane, int maxPkt = 0);

    /**
     * @brief Czyści wykres i wyświetla komunikat startowy.
     *
     * Wywoływane gdy użytkownik klika inną stację –
     * stary wykres znika i pojawia się tekst "Wybierz stację...".
     */
    void clear();

protected:
    /**
     * @brief Główna metoda rysowania – wywoływana automatycznie przez Qt.
     *
     * Qt wywołuje paintEvent() gdy widget musi się przerysować.
     * NIE wywołuj tej metody ręcznie – zamiast tego wywołaj update()
     * które poinformuje Qt że widget chce się przerysować.
     *
     * @param event Informacje o obszarze wymagającym przerysowania (nieużywane)
     */
    void paintEvent(QPaintEvent* event) override;

private:
    // ── Stan wewnętrzny ───────────────────────────────────────────────────────
    MeasurementData m_dane;      ///< Aktualnie wyświetlane dane pomiarowe
    int             m_maxPkt = 0; ///< Limit punktów (0 = bez limitu)
    bool            m_maDane = false; ///< Czy są jakieś dane do wyświetlenia

    // ── Pomocnicze metody rysowania ───────────────────────────────────────────
    // Każda odpowiada za jeden element wykresu
    // Podzielone na osobne metody żeby paintEvent() był czytelny

    /** @brief Rysuje poziome linie siatki i ramkę obszaru wykresu */
    void rysujSiatke(QPainter& p, const QRectF& area,
                     double minV, double maxV, int n);

    /** @brief Rysuje linię łączącą punkty + gradient wypełnienia pod nią */
    void rysujLinie(QPainter& p, const QRectF& area,
                    const std::vector<std::pair<std::string,double>>& pts,
                    double minV, double maxV);

    /** @brief Rysuje etykiety dat na osi X (na dole wykresu) */
    void rysujEtykietyX(QPainter& p, const QRectF& area,
                        const std::vector<std::pair<std::string,double>>& pts);

    /** @brief Rysuje wartości liczbowe na osi Y (po lewej stronie) */
    void rysujEtykietyY(QPainter& p, const QRectF& area,
                        double minV, double maxV);
};
