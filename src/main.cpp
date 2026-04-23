/**
 * @file main.cpp
 * @brief Punkt wejścia aplikacji Monitor Jakości Powietrza
 *
 * Tworzy instancje klienta API, bazy danych i interfejsu konsolowego,
 * a następnie uruchamia główną pętlę programu.
 *
 * @par Wzorzec projektowy
 * Stosuje wzorzec **Dependency Injection** – obiekty API i bazy danych
 * są tworzone raz w main() i przekazywane do ConsoleUI przez referencję.
 * Ułatwia to testowanie i wymianę implementacji bez modyfikacji UI.
 */

#include <iostream>
#include "api/GiosApiClient.h"
#include "database/JsonDatabase.h"
#include "ui/ConsoleUI.h"

int main() {
    // Ustaw kodowanie UTF-8 (Windows – polskie znaki w konsoli)
#ifdef _WIN32
    system("chcp 65001 > nul");
#endif

    GiosApiClient api;
    JsonDatabase  baza("baza_danych.json");
    ConsoleUI     ui(api, baza);

    ui.uruchom();
    return 0;
}
