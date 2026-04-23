/**
 * @file main_gui.cpp
 * @brief Punkt wejścia aplikacji Qt – Monitor Jakości Powietrza
 *
 * Inicjalizuje QApplication, tworzy GiosApiClient, JsonDatabase
 * oraz MainWindow i uruchamia pętlę zdarzeń.
 */

#include <QApplication>
#include <QFont>
#include "api/GiosApiClient.h"
#include "database/JsonDatabase.h"
#include "gui/MainWindow.h"

int main(int argc, char* argv[]) {
#ifdef _WIN32
    system("chcp 65001 > nul");
#endif

    QApplication app(argc, argv);
    app.setApplicationName("Monitor Jakości Powietrza");
    app.setApplicationVersion("2.0");
    app.setOrganizationName("JPO 2025/26");

    // Czcionka globalna – Bahnschrift SemiCondensed
    QFont font("Bahnschrift SemiCondensed");
    if (!font.exactMatch()) font.setFamily("Bahnschrift");
    font.setPointSize(10);
    app.setFont(font);

    GiosApiClient api;
    JsonDatabase  baza("baza_danych.json");
    MainWindow    okno(api, baza);
    okno.show();

    return app.exec();
}
