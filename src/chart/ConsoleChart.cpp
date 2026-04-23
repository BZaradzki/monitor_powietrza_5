#include "ConsoleChart.h"

// ── Biblioteki wyjścia i formatowania ─────────────────────────────────────────
#include <iostream>  // std::cout – wypisywanie na ekran
#include <iomanip>   // std::setw, std::fixed, std::setprecision – formatowanie liczb

// ── Biblioteki do obliczeń ────────────────────────────────────────────────────
#include <vector>    // std::vector – dynamiczna tablica punktów i siatki
#include <algorithm> // std::min, std::max, std::clamp, std::reverse
#include <cmath>     // std::round – zaokrąglanie do najbliższej liczby całkowitej

void ConsoleChart::rysuj(const MeasurementData& dane,
                          const std::string& tytul,
                          int maxPkt) {

    // ── KROK 1: Zbierz ważne pomiary ─────────────────────────────────────────
    // Pomijamy wartości null (brak pomiaru w danej godzinie)
    // std::pair<string, double> to para: (data, wartość)
    std::vector<std::pair<std::string, double>> punkty;
    for (const auto& mv : dane.values)
        if (mv.value.has_value()) // has_value() = false gdy pomiar był null
            punkty.push_back({mv.date, mv.value.value()});

    // ── KROK 2: Odwróć kolejność ──────────────────────────────────────────────
    // API GIOŚ zwraca pomiary od najnowszych do najstarszych
    // Wykres powinien iść od lewej (najstarszy) do prawej (najnowszy)
    std::reverse(punkty.begin(), punkty.end());

    // Jeśli po filtrowaniu null-i nie ma żadnych danych
    if (punkty.empty()) {
        std::cout << "\n  [Brak danych do wyświetlenia]\n";
        return;
    }

    // ── KROK 3: Ogranicz liczbę punktów ──────────────────────────────────────
    // Bierzemy ostatnie maxPkt punktów (bo już odwróciliśmy kolejność,
    // to są najnowsze pomiary na końcu wektora)
    if (maxPkt > 0 && static_cast<int>(punkty.size()) > maxPkt)
        punkty = {punkty.end() - maxPkt, punkty.end()};

    const int n = static_cast<int>(punkty.size()); // liczba punktów do narysowania
    const int W = SZEROKOSC; // szerokość siatki (72 znaki)
    const int H = WYSOKOSC;  // wysokość siatki (18 linii)

    // ── KROK 4: Znajdź zakres wartości ───────────────────────────────────────
    // Potrzebujemy min i max żeby wiedzieć jak skalować wykres
    double minV = punkty[0].second, maxV = punkty[0].second;
    for (const auto& [d, v] : punkty) {
        minV = std::min(minV, v);
        maxV = std::max(maxV, v);
    }

    // Zabezpieczenie gdy wszystkie wartości są równe (np. wszystko 0.0)
    // rozp < 1e-9 oznacza "praktycznie zero"
    double rozp = maxV - minV;
    if (rozp < 1e-9) rozp = 1.0;

    // Dodaj 5% marginesu powyżej i poniżej żeby wykres nie dotykał krawędzi
    double dol    = minV - rozp * 0.05;
    double gora   = maxV + rozp * 0.05;
    double zakres = gora - dol; // pełny zakres osi Y

    // ── KROK 5: Utwórz pustą siatkę znaków ───────────────────────────────────
    // H wierszy, każdy wiersz to string W spacji
    // Na tej siatce będziemy "rysować" wstawiając znaki
    std::vector<std::string> grid(H, std::string(W, ' '));

    // ── KROK 6: Lambdy do przeliczania pozycji ────────────────────────────────
    // Lambda to anonimowa funkcja definiowana w miejscu użycia
    // [&] oznacza że lambda "widzi" wszystkie zmienne z zewnątrz

    // Przelicza indeks punktu (0..n-1) na kolumnę siatki (0..W-1)
    // Rozkłada punkty równomiernie na szerokości wykresu
    auto toCol = [&](int i) -> int {
        return std::clamp(
            static_cast<int>(std::round((double)i / (n - 1 + 1e-9) * (W - 1))),
            0, W - 1); // clamp = ogranicz do przedziału [0, W-1]
    };

    // Przelicza wartość pomiaru na wiersz siatki (0..H-1)
    // Wiersz 0 = góra siatki = maksymalna wartość
    // Wiersz H-1 = dół siatki = minimalna wartość
    auto toRow = [&](double v) -> int {
        return std::clamp(
            H - 1 - static_cast<int>(std::round((v - dol) / zakres * (H - 1))),
            0, H - 1);
    };

    // ── KROK 7: Rysuj punkty i łączniki ──────────────────────────────────────
    for (int i = 0; i < n; ++i) {
        int col = toCol(i);
        int row = toRow(punkty[i].second);

        // Wstaw gwiazdkę jako punkt pomiarowy
        grid[row][col] = '*';

        // Narysuj łącznik między tym punktem a następnym
        if (i + 1 < n) {
            int col2 = toCol(i + 1);
            int row2 = toRow(punkty[i + 1].second);

            if (col < col2) {
                // Interpolacja liniowa – dla każdej kolumny między punktami
                // oblicz gdzie powinna być linia i wstaw '-'
                for (int c = col + 1; c < col2; ++c) {
                    // t = postęp od 0.0 (przy lewym punkcie) do 1.0 (przy prawym)
                    double t = (double)(c - col) / (col2 - col);
                    // Liniowa interpolacja między wierszami dwóch punktów
                    int r = std::clamp(
                        static_cast<int>(std::round(row + t * (row2 - row))),
                        0, H - 1);
                    // Wstaw '-' tylko jeśli komórka jest pusta (nie nadpisuj '*')
                    if (grid[r][c] == ' ') grid[r][c] = '-';
                }
            }
        }
    }

    // ── KROK 8: Wypisz wykres na ekran ────────────────────────────────────────

    // Ramka górna i tytuł wycentrowany
    std::string linia(W + 9, '=');
    std::cout << "\n  " << linia << "\n";
    int pad = ((int)linia.size() - (int)tytul.size()) / 2 + 2;
    std::cout << std::string(std::max(0, pad), ' ') << tytul << "\n";
    std::cout << "  " << linia << "\n";

    // Rysuj każdy wiersz siatki z wartością osi Y po lewej
    for (int row = 0; row < H; ++row) {
        // Oblicz wartość Y dla tego wiersza (góra = gora, dół = dol)
        double yVal = gora - (double)row / (H - 1) * zakres;
        // setw(7) = szerokość pola 7 znaków, fixed = bez notacji naukowej
        // setprecision(1) = jeden znak po przecinku
        std::cout << std::setw(7) << std::fixed << std::setprecision(1) << yVal
                  << "  │" << grid[row] << "\n";
    }

    // Oś X – pozioma linia na dole
    std::cout << "         └" << std::string(W, '─') << "\n";

    // Etykiety osi X – daty co mniej więcej 1/6 szerokości wykresu
    // Przykład: "04-22 12" oznacza 22 kwietnia, godzina 12
    int krok = std::max(1, n / 6); // co ile punktów wstawiamy etykietę
    std::string xOsLabels(W + 10, ' '); // string wypełniony spacjami
    for (int i = 0; i < n; i += krok) {
        int col = toCol(i) + 10; // +10 żeby wyrównać z osią Y po lewej

        // Wytnij z daty tylko "MM-DD HH" (8 znaków od pozycji 5)
        // Pełna data wygląda np. "2025-04-22 12:00:00"
        //                         0123456789...
        //                              ^pozycja 5, długość 8 = "04-22 12"
        std::string etk = (punkty[i].first.size() >= 13)
                        ? punkty[i].first.substr(5, 8)
                        : punkty[i].first;

        // Wpisz etykietę znak po znaku do stringa z etykietami
        for (int k = 0; k < (int)etk.size() && col + k < (int)xOsLabels.size(); ++k)
            xOsLabels[col + k] = etk[k];
    }
    std::cout << xOsLabels << "\n";

    // Legenda pod wykresem
    std::cout << "\n  Parametr : " << dane.key
              << "  |  Punktów na wykresie: " << n
              << "\n  " << linia << "\n\n";
}
