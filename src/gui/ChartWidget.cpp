#include "gui/ChartWidget.h"

// ── Biblioteki Qt do rysowania ────────────────────────────────────────────────
#include <QPainter>      // Główna klasa do rysowania 2D w Qt
#include <QPainterPath>  // Ścieżka wektorowa – używana do rysowania linii i wypełnień

// ── Standardowe biblioteki ────────────────────────────────────────────────────
#include <algorithm> // std::min, std::max, std::reverse
#include <cmath>     // std::round – zaokrąglanie

// ══════════════════════════════════════════════════════════════════════════════
// KONSTRUKTOR
// ══════════════════════════════════════════════════════════════════════════════

ChartWidget::ChartWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(400, 220); // widget nie może być mniejszy niż 400×220 px
    setStyleSheet("background-color: #150808; border-radius: 8px; border: 1px solid #3d1515;");
}

// ══════════════════════════════════════════════════════════════════════════════
// PUBLICZNE METODY
// ══════════════════════════════════════════════════════════════════════════════

void ChartWidget::setDane(const MeasurementData& dane, int maxPkt) {
    m_dane   = dane;   // zapisz dane do prywatnego pola
    m_maxPkt = maxPkt;
    m_maDane = true;   // flaga że mamy dane do wyświetlenia
    update();          // poinformuj Qt że widget chce się przerysować
    // update() NIE rysuje od razu – planuje przerysowanie przy następnym
    // przejściu pętli zdarzeń Qt (bardzo krótka chwila później)
}

void ChartWidget::clear() {
    m_maDane = false; // wyczyść flagę
    update();         // przerysuj – teraz paintEvent wyświetli komunikat startowy
}

// ══════════════════════════════════════════════════════════════════════════════
// paintEvent – GŁÓWNA METODA RYSOWANIA
// Wywoływana automatycznie przez Qt gdy widget musi się przerysować.
// ══════════════════════════════════════════════════════════════════════════════

void ChartWidget::paintEvent(QPaintEvent*) {
    // QPainter to "pędzel" – przez niego rysujemy wszystko na ekranie
    QPainter p(this); // this = rysuj na tym widgecie

    // Antialiasing = wygładzanie krawędzi – linie nie są "schodkowe" ale gładkie
    p.setRenderHint(QPainter::Antialiasing);

    // Wypełnij całe tło ciemnym kolorem
    p.fillRect(rect(), QColor("#150808")); // rect() = prostokąt całego widgetu

    // Jeśli nie ma danych – wyświetl komunikat i zakończ
    if (!m_maDane) {
        p.setPen(QColor("#7a4040")); // kolor tekstu
        p.drawText(rect(), Qt::AlignCenter, "Wybierz stację → czujnik → Pobierz dane");
        return; // wyjdź z metody – nie rysuj wykresu
    }

    // ── Przygotuj punkty do rysowania ────────────────────────────────────────
    // Zbierz tylko ważne pomiary (pomijamy null-e)
    std::vector<std::pair<std::string, double>> pts;
    for (const auto& mv : m_dane.values)
        if (mv.value.has_value())
            pts.push_back({mv.date, mv.value.value()});

    // API zwraca od najnowszych – odwróć żeby wykres szedł od lewej do prawej
    std::reverse(pts.begin(), pts.end());

    // Ogranicz do maxPkt ostatnich punktów (np. ostatnie 48h)
    if (m_maxPkt > 0 && (int)pts.size() > m_maxPkt)
        pts = {pts.end() - m_maxPkt, pts.end()};

    if (pts.empty()) {
        p.setPen(QColor("#c0392b"));
        p.drawText(rect(), Qt::AlignCenter, "Brak danych pomiarowych");
        return;
    }

    // ── Zdefiniuj obszar rysowania (z marginesami na osie) ───────────────────
    // Marginesy zostawiają miejsce na etykiety osi Y (lewa strona) i X (dół)
    const int margL = 58; // lewy margines – miejsce na wartości osi Y
    const int margR = 12; // prawy margines
    const int margT = 20; // górny margines – miejsce na tytuł
    const int margB = 40; // dolny margines – miejsce na daty osi X

    // QRectF – prostokąt zmiennoprzecinkowy definiujący obszar wykresu
    QRectF area(margL, margT,
                width()  - margL - margR,  // szerokość = szerokość widgetu - marginesy
                height() - margT - margB); // wysokość = wysokość widgetu - marginesy

    // ── Oblicz zakres wartości ────────────────────────────────────────────────
    double minV = pts[0].second, maxV = pts[0].second;
    for (const auto& [d, v] : pts) {
        minV = std::min(minV, v);
        maxV = std::max(maxV, v);
    }
    double rozp = maxV - minV;
    if (rozp < 1e-9) rozp = 1.0; // zabezpieczenie gdy wszystkie wartości równe

    // Dodaj 8% marginesu żeby wykres nie dotykał krawędzi obszaru
    minV -= rozp * 0.08;
    maxV += rozp * 0.08;

    // ── Rysuj poszczególne elementy wykresu ───────────────────────────────────
    // Kolejność jest ważna – każda warstwa rysuje się na poprzedniej
    rysujSiatke(p, area, minV, maxV, (int)pts.size());  // 1. siatka (najniżej)
    rysujEtykietyY(p, area, minV, maxV);                // 2. wartości osi Y
    rysujEtykietyX(p, area, pts);                       // 3. daty osi X
    rysujLinie(p, area, pts, minV, maxV);               // 4. linia (najwyżej)

    // ── Tytuł wykresu (kod parametru i jednostka) ─────────────────────────────
    p.setPen(QColor("#f0d0d0"));
    QFont f = p.font();
    f.setPointSize(9);
    f.setBold(true);
    p.setFont(f);
    p.drawText(QRectF(margL, 3, area.width(), margT - 3),
               Qt::AlignCenter,
               QString::fromStdString(m_dane.key) + " [μg/m³]");
}

// ══════════════════════════════════════════════════════════════════════════════
// POMOCNICZE METODY RYSOWANIA
// ══════════════════════════════════════════════════════════════════════════════

void ChartWidget::rysujSiatke(QPainter& p, const QRectF& area,
                               double /*minV*/, double /*maxV*/, int /*n*/) {
    // Poziome linie siatki – przerywane, ciemny kolor żeby nie dominowały
    QPen gridPen(QColor("#2a0e0e"), 1, Qt::DotLine);
    p.setPen(gridPen);
    int linie = 5; // 5 poziomych linii siatki + linia na samym dole
    for (int i = 0; i <= linie; ++i) {
        // Rozkładamy linie równomiernie w obszarze wykresu
        double y = area.top() + area.height() * i / linie;
        p.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
    }

    // Ramka obszaru wykresu – ciemna bordo
    p.setPen(QColor("#6b1a1a"));
    p.drawRect(area);
}

void ChartWidget::rysujEtykietyY(QPainter& p, const QRectF& area,
                                  double minV, double maxV) {
    QFont f = p.font();
    f.setPointSize(8);
    f.setBold(false);
    p.setFont(f);
    p.setPen(QColor("#c09090")); // jasnoróżowy kolor etykiet

    int linie = 5; // tyle samo co linii siatki – etykiety przy każdej
    for (int i = 0; i <= linie; ++i) {
        // Oblicz wartość dla tej linii siatki (góra = max, dół = min)
        double val = maxV - (maxV - minV) * i / linie;
        double y   = area.top() + area.height() * i / linie;

        // Narysuj wartość po lewej stronie obszaru wykresu
        // Qt::AlignRight = wyrównaj do prawej krawędzi prostokąta
        p.drawText(QRectF(0, y - 10, area.left() - 4, 20),
                   Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(val, 'f', 1)); // 'f' = bez notacji naukowej, 1 miejsce po przecinku
    }
}

void ChartWidget::rysujEtykietyX(QPainter& p, const QRectF& area,
                                  const std::vector<std::pair<std::string,double>>& pts) {
    if (pts.empty()) return;

    QFont f = p.font();
    f.setPointSize(7); // mniejsza czcionka żeby daty się zmieściły
    p.setFont(f);
    p.setPen(QColor("#c09090"));

    int n = (int)pts.size();
    int krok = std::max(1, n / 6); // co ile punktów wstawiamy etykietę

    for (int i = 0; i < n; i += krok) {
        // Oblicz pozycję X na ekranie dla tego punktu
        double x = area.left() + (double)i / (n - 1 + 1e-9) * area.width();

        // Wytnij z daty tylko "MM-DD HH:MM" – pełna data to "2025-04-22 12:00:00"
        // mid(5, 8) = zacznij od pozycji 5, weź 8 znaków = "04-22 12"
        QString etk = QString::fromStdString(pts[i].first);
        if (etk.length() >= 13) etk = etk.mid(5, 8);

        // Narysuj etykietę wyśrodkowaną pod punktem, poniżej obszaru wykresu
        p.drawText(QRectF(x - 24, area.bottom() + 4, 48, 18),
                   Qt::AlignCenter, etk);
    }
}

void ChartWidget::rysujLinie(QPainter& p, const QRectF& area,
                              const std::vector<std::pair<std::string,double>>& pts,
                              double minV, double maxV) {
    if (pts.size() < 1) return;

    int n = (int)pts.size();
    double zakres = maxV - minV;
    if (zakres < 1e-9) zakres = 1.0;

    // Lambdy do przeliczania indeksu/wartości na współrzędne ekranowe
    // Takie samo podejście jak w ConsoleChart ale z pikselami zamiast znaków

    // Przelicza indeks punktu na współrzędną X na ekranie
    auto toX = [&](int i) {
        return area.left() + (double)i / (n - 1 + 1e-9) * area.width();
    };

    // Przelicza wartość pomiaru na współrzędną Y na ekranie
    // Odejmujemy od area.bottom() bo Y rośnie w dół (standard ekranowy)
    // ale my chcemy żeby wyższe wartości były wyżej na wykresie
    auto toY = [&](double v) {
        return area.bottom() - (v - minV) / zakres * area.height();
    };

    // ── Wypełnienie pod linią (gradient) ──────────────────────────────────────
    // QPainterPath = ścieżka wektorowa – definiujemy kształt do wypełnienia
    if (n > 1) {
        QPainterPath fill;
        fill.moveTo(toX(0), area.bottom()); // zacznij na dole pod pierwszym punktem
        for (int i = 0; i < n; ++i)
            fill.lineTo(toX(i), toY(pts[i].second)); // prowadź wzdłuż danych
        fill.lineTo(toX(n - 1), area.bottom()); // wróć na dół pod ostatnim punktem
        fill.closeSubpath(); // zamknij kształt

        // QLinearGradient = gradient liniowy z góry na dół
        // Góra = półprzezroczysty bordo, dół = prawie przezroczysty
        QLinearGradient grad(0, area.top(), 0, area.bottom());
        grad.setColorAt(0.0, QColor(192, 57, 43, 120)); // rgba: bordo, alpha=120/255
        grad.setColorAt(1.0, QColor(192, 57, 43,   5)); // prawie przezroczysty
        p.fillPath(fill, grad);
    }

    // ── Linia wykresu ─────────────────────────────────────────────────────────
    // QPen definiuje wygląd linii: kolor, grubość, styl końcówek
    QPen linePen(QColor("#e74c3c"), 2); // jaskrawa czerwień, grubość 2px
    linePen.setCapStyle(Qt::RoundCap);   // zaokrąglone końce linii
    linePen.setJoinStyle(Qt::RoundJoin); // zaokrąglone połączenia
    p.setPen(linePen);

    // QPainterPath dla linii – efektywniejsze niż rysowanie wielu odcinków
    QPainterPath path;
    path.moveTo(toX(0), toY(pts[0].second)); // zacznij od pierwszego punktu
    for (int i = 1; i < n; ++i)
        path.lineTo(toX(i), toY(pts[i].second)); // prowadź do kolejnych
    p.drawPath(path);

    // ── Punkty pomiarowe (kółka) ──────────────────────────────────────────────
    p.setPen(Qt::NoPen);               // brak obramowania kółek
    p.setBrush(QColor("#ff6b6b"));     // wypełnienie: jaśniejsza czerwień
    for (int i = 0; i < n; ++i) {
        double x = toX(i), y = toY(pts[i].second);
        // Rysuj kółko o promieniu 3.5px wyśrodkowane na punkcie
        p.drawEllipse(QPointF(x, y), 3.5, 3.5);
    }
}
