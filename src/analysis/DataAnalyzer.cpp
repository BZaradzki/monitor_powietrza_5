#include "DataAnalyzer.h"

// ── Biblioteki do obliczeń ────────────────────────────────────────────────────
#include <algorithm> // std::min_element, std::max_element – szukanie min i max
#include <numeric>   // std::accumulate – sumowanie (nieużywane bezpośrednio, ale dobrze mieć)
#include <cmath>     // std::abs – wartość bezwzględna (do sprawdzenia czy mianownik ≈ 0)

// ══════════════════════════════════════════════════════════════════════════════
// analizuj() – główna metoda, wywołuje wszystkie obliczenia
// ══════════════════════════════════════════════════════════════════════════════

std::optional<WynikAnalizy> DataAnalyzer::analizuj(const MeasurementData& dane) {

    // ── KROK 1: Odfiltruj null-e ──────────────────────────────────────────────
    // Niektóre pomiary mogą być null gdy czujnik nie działał w danej godzinie.
    // Nie możemy ich brać pod uwagę w obliczeniach – zbieramy tylko "ważne".
    // std::pair<string, double> = para (data, wartość)
    std::vector<std::pair<std::string, double>> wazne;
    for (const auto& mv : dane.values)
        if (mv.value.has_value()) // has_value() = pomiar istnieje (nie jest null)
            wazne.push_back({mv.date, mv.value.value()});

    // Jeśli po odfiltrowania null-i nie ma żadnych danych – zwróć nullopt
    // std::nullopt to specjalna wartość oznaczająca "brak wyniku"
    // (jak null w Javie, ale bezpieczniejszy)
    if (wazne.empty()) return std::nullopt;

    WynikAnalizy w;
    w.liczbaWartosci = static_cast<int>(wazne.size());

    // ── KROK 2: Minimum i maksimum ────────────────────────────────────────────
    // std::min_element szuka elementu z najmniejszą wartością
    // Lambda jako komparator mówi "porównuj po drugim elemencie pary" (czyli wartości)
    // minIt to iterator (wskaźnik) na znaleziony element
    auto minIt = std::min_element(wazne.begin(), wazne.end(),
        [](const auto& a, const auto& b){ return a.second < b.second; });
    auto maxIt = std::max_element(wazne.begin(), wazne.end(),
        [](const auto& a, const auto& b){ return a.second < b.second; });

    // ->second to wartość, ->first to data
    w.minimum     = minIt->second;
    w.dataMinimum = minIt->first;  // kiedy wystąpiło minimum
    w.maximum     = maxIt->second;
    w.dataMaximum = maxIt->first;  // kiedy wystąpiło maksimum

    // ── KROK 3: Średnia arytmetyczna ──────────────────────────────────────────
    // Klasyczna średnia: suma wszystkich wartości / liczba wartości
    double suma = 0.0;
    for (const auto& [d, v] : wazne) suma += v; // structured binding: d=data, v=wartość
    w.srednia = suma / static_cast<double>(wazne.size());

    // ── KROK 4: Trend ─────────────────────────────────────────────────────────
    // obliczTrend potrzebuje samych wartości bez dat – wyciągamy je do osobnego wektora
    std::vector<double> vals;
    vals.reserve(wazne.size()); // rezerwuj pamięć z góry – optymalizacja
    for (const auto& [d, v] : wazne) vals.push_back(v);
    w.trend = obliczTrend(vals);

    // Progi ±0.5 do klasyfikacji trendu – wartości poniżej ±0.5 traktujemy jako stabilny
    if      (w.trend >  0.5) w.opisTrendu = "rosnący ↑";
    else if (w.trend < -0.5) w.opisTrendu = "malejący ↓";
    else                     w.opisTrendu = "stabilny →";

    return w; // zwróć wypełnioną strukturę opakowaną w optional
}

// ══════════════════════════════════════════════════════════════════════════════
// filtrujZakres() – zwraca tylko pomiary z podanego przedziału dat
// ══════════════════════════════════════════════════════════════════════════════

MeasurementData DataAnalyzer::filtrujZakres(const MeasurementData& dane,
                                              const std::string& od,
                                              const std::string& do_) {
    // Tworzymy nowy obiekt z tymi samymi metadanymi (key, sensorId)
    // ale z pustą listą pomiarów – będziemy ją wypełniać
    MeasurementData wynik;
    wynik.key      = dane.key;
    wynik.sensorId = dane.sensorId;

    for (const auto& mv : dane.values)
        // Porównanie stringów działa tu jak porównanie dat bo format to
        // "YYYY-MM-DD HH:MM:SS" – porządek leksykograficzny = chronologiczny
        // >= od   = data pomiaru jest po dacie początku zakresu
        // <= do_  = data pomiaru jest przed datą końca zakresu
        if (mv.date >= od && mv.date <= do_)
            wynik.values.push_back(mv);

    return wynik;
}

// ══════════════════════════════════════════════════════════════════════════════
// procentBrakow() – ile procent pomiarów to null
// ══════════════════════════════════════════════════════════════════════════════

double DataAnalyzer::procentBrakow(const MeasurementData& dane) {
    // Zabezpieczenie przed dzieleniem przez zero
    if (dane.values.empty()) return 0.0;

    int braki = 0;
    for (const auto& mv : dane.values)
        if (!mv.value.has_value()) ++braki; // brak wartości = null = brak pomiaru

    // Mnożymy przez 100.0 żeby dostać procenty zamiast ułamka
    // static_cast<double> żeby dzielenie było zmiennoprzecinkowe a nie całkowite
    return 100.0 * braki / static_cast<double>(dane.values.size());
}

// ══════════════════════════════════════════════════════════════════════════════
// obliczTrend() – regresja liniowa metodą najmniejszych kwadratów (MNK)
//
// Matematyka za tym:
// Mamy n punktów: (0, y0), (1, y1), (2, y2), ..., (n-1, y_{n-1})
// Szukamy prostej y = a*x + b która "najlepiej pasuje" do tych punktów.
// "Najlepiej" = minimalizuje sumę kwadratów odchyleń (stąd nazwa MNK).
//
// Wzór na współczynnik kierunkowy a:
//        n * Σ(x*y)  -  Σx * Σy
// a = ────────────────────────────
//        n * Σ(x²)  -  (Σx)²
//
// Jeśli a > 0 = linia idzie w górę = trend rosnący
// Jeśli a < 0 = linia idzie w dół  = trend malejący
// ══════════════════════════════════════════════════════════════════════════════

double DataAnalyzer::obliczTrend(const std::vector<double>& v) {
    // Potrzebujemy co najmniej 2 punktów żeby mówić o trendzie
    if (v.size() < 2) return 0.0;

    int n = static_cast<int>(v.size());

    // Obliczamy sumy potrzebne do wzoru
    double sumX  = 0; // Σx   – suma indeksów (0+1+2+...+n-1)
    double sumY  = 0; // Σy   – suma wartości pomiarów
    double sumXY = 0; // Σx*y – suma iloczynów indeks*wartość
    double sumX2 = 0; // Σx²  – suma kwadratów indeksów

    for (int i = 0; i < n; ++i) {
        sumX  += i;           // indeks jako oś X (czas)
        sumY  += v[i];        // wartość pomiaru jako oś Y
        sumXY += i * v[i];    // iloczyn
        sumX2 += i * i;       // kwadrat indeksu
    }

    // Mianownik wzoru MNK
    double mian = n * sumX2 - sumX * sumX;

    // Jeśli mianownik ≈ 0 to wszystkie x są takie same – nie ma trendu
    // std::abs – wartość bezwzględna (moduł liczby)
    if (std::abs(mian) < 1e-9) return 0.0;

    // Właściwy wzór na współczynnik kierunkowy
    return (n * sumXY - sumX * sumY) / mian;
}
