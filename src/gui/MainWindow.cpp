#include "gui/MainWindow.h"
#include "analysis/DataAnalyzer.h"

// ── Biblioteki Qt do budowania layoutu ───────────────────────────────────────
#include <QVBoxLayout>  // Układ pionowy – widgety jeden pod drugim
#include <QHBoxLayout>  // Układ poziomy – widgety obok siebie
#include <QGridLayout>  // Układ siatkowy (nieużywany bezpośrednio, ale dobrze mieć)
#include <QHeaderView>  // Nagłówki tabeli (setSectionResizeMode)
#include <QStatusBar>   // Pasek statusu u dołu okna (ukrywamy go)
#include <QApplication> // QApplication::processEvents() – odświeżanie GUI
#include <QScrollArea>  // Obszar ze scrollem (nieużywany bezpośrednio)

// ── Standardowe biblioteki ────────────────────────────────────────────────────
#include <iomanip>  // std::fixed, std::setprecision – formatowanie liczb
#include <sstream>  // std::ostringstream – budowanie tekstu

// ══════════════════════════════════════════════════════════════════════════════
// ApiFetcher – IMPLEMENTACJA WĄTKU ROBOCZEGO
// ══════════════════════════════════════════════════════════════════════════════

ApiFetcher::ApiFetcher(GiosApiClient& api, QObject* parent)
    : QThread(parent), m_api(api) {}

void ApiFetcher::ustawZadanie(Zadanie z, const QString& param, int id) {
    // Zapisz parametry przed uruchomieniem wątku
    m_zadanie = z;
    m_param   = param;
    m_id      = id;
}

void ApiFetcher::run() {
    // Ta metoda wykonuje się w OSOBNYM WĄTKU (nie w wątku GUI)
    // Dlatego możemy tu robić długie operacje sieciowe bez zamrożenia okna
    try {
        switch (m_zadanie) {
        case Zadanie::StacjeWszystkie:
            // emit = wyślij sygnał – Qt bezpiecznie prześle go do głównego wątku
            emit gotowe_stacje(m_api.pobierzWszystkieStacje());
            break;
        case Zadanie::StacjeMiasto:
            emit gotowe_stacje(m_api.pobierzStacjeWMiescie(m_param.toStdString()));
            break;
        case Zadanie::Czujniki:
            emit gotowe_czujniki(m_api.pobierzCzujniki(m_id));
            break;
        case Zadanie::Pomiary:
            emit gotowe_pomiary(m_api.pobierzPomiary(m_id));
            break;
        }
    } catch (const BladBrakuDanych& e) {
        // HTTP 400 – stacja archiwalna – cichy żółty komunikat
        emit brakDanych(QString::fromStdString(e.what()));
    } catch (const std::exception& e) {
        // Każdy inny błąd – czerwony komunikat
        emit blad(QString::fromStdString(e.what()));
    }
    // Po zakończeniu run() wątek się kończy automatycznie
}

// ══════════════════════════════════════════════════════════════════════════════
// StatTile – IMPLEMENTACJA KAFELKA
// ══════════════════════════════════════════════════════════════════════════════

StatTile::StatTile(const QString& ikona, const QString& etykieta, QWidget* parent)
    : QFrame(parent)
{
    setObjectName("StatTile"); // nazwa dla CSS – styl "#StatTile { ... }"
    setMinimumSize(130, 100);

    // QVBoxLayout = widgety ułożone pionowo
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(12, 10, 12, 10);
    lay->setSpacing(2);

    // Górny wiersz: ikona + etykieta obok siebie (QHBoxLayout)
    auto* topRow = new QHBoxLayout();
    m_ikonaLabel    = new QLabel(ikona);
    m_etykietaLabel = new QLabel(etykieta.toUpper()); // wielkie litery przez CSS
    m_ikonaLabel->setObjectName("TileIkona");
    m_etykietaLabel->setObjectName("TileEtykieta");
    topRow->addWidget(m_ikonaLabel);
    topRow->addWidget(m_etykietaLabel);
    topRow->addStretch(); // wypełnij resztę przestrzenią

    // Duża liczba (np. "2.4")
    m_wartoscLabel = new QLabel("—");
    m_wartoscLabel->setObjectName("TileWartosc");

    // Jednostka (np. "μg/m³")
    m_jednostkaLabel = new QLabel("");
    m_jednostkaLabel->setObjectName("TileJednostka");

    // Mały podpis (np. data minimum)
    m_subLabel = new QLabel("");
    m_subLabel->setObjectName("TileSub");
    m_subLabel->setWordWrap(true); // zawijaj tekst jeśli za długi

    lay->addLayout(topRow);
    lay->addWidget(m_wartoscLabel);
    lay->addWidget(m_jednostkaLabel);
    lay->addStretch();
    lay->addWidget(m_subLabel);
}

void StatTile::setValue(const QString& w)  { m_wartoscLabel->setText(w); }
void StatTile::setUnit(const QString& u)   { m_jednostkaLabel->setText(u); }
void StatTile::setSub(const QString& s)    { m_subLabel->setText(s); }
void StatTile::reset() {
    // Przywróć stan "brak danych" – myślnik zamiast wartości
    m_wartoscLabel->setText("—");
    m_jednostkaLabel->setText("");
    m_subLabel->setText("");
}

// ══════════════════════════════════════════════════════════════════════════════
// MainWindow – KONSTRUKTOR
// Tu budujemy cały interfejs i podłączamy sygnały do slotów.
// ══════════════════════════════════════════════════════════════════════════════

MainWindow::MainWindow(GiosApiClient& api, JsonDatabase& baza, QWidget* parent)
    : QMainWindow(parent), m_api(api), m_baza(baza)
{
    setWindowTitle("Monitor Jakości Powietrza");
    setMinimumSize(1140, 700);
    resize(1360, 780);

    // ── Globalny stylesheet (CSS dla Qt) ──────────────────────────────────────
    // Qt używa podzbioru CSS do stylowania widgetów.
    // Selektor "#NazwaObiektu" odpowiada setObjectName("NazwaObiektu").
    // Selektor "QNazwaKlasy" styluje wszystkie widgety tej klasy.
    setStyleSheet(
        "* { font-family: 'Bahnschrift SemiCondensed', 'Bahnschrift', sans-serif; }"
        "QMainWindow, QWidget { background:#1a0a0a; color:#f0d0d0; }"
        "#Header { background: qlineargradient(x1:0,y1:0,x2:1,y2:0,"
        "  stop:0 #3d0a0a, stop:0.5 #2a0707, stop:1 #1a0a0a);"
        "  border-bottom: 2px solid #6b1a1a; }"
        "#AppTitle { color:#ff6b6b; font-size:18px; font-weight:bold; letter-spacing:2px; }"
        "#Sidebar { background:#150606; border-right: 2px solid #3d1515; }"
        "#SideSection { color:#c0392b; font-size:10px; font-weight:bold;"
        "  letter-spacing:2px; padding:6px 10px 2px 10px; }"
        "#SideStacjaLabel { color:#ff9090; font-size:11px; padding: 4px 10px;"
        "  background:#220d0d; border-radius:4px; margin:4px; }"
        "QLineEdit { background:#2a0e0e; border:1px solid #7a2020;"
        "  border-radius:6px; padding:5px 10px; color:#f0d0d0; font-size:12px; }"
        "QLineEdit:focus { border-color:#c0392b; background:#331010; }"
        "QPushButton { background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "  stop:0 #7a1a1a, stop:1 #5a0e0e); border:1px solid #9b2c2c;"
        "  border-radius:6px; padding:5px 12px; color:#ffd0d0; font-weight:bold; }"
        "QPushButton:hover { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "  stop:0 #9b2c2c,stop:1 #7a1a1a); border-color:#e05555; }"
        "QPushButton:pressed { background:#4a0a0a; }"
        "QPushButton:disabled { background:#2a1010; color:#5a3333; border-color:#3d1515; }"
        "QTableWidget { background:#0f0404; gridline-color:#2a0e0e; border:none;"
        "  selection-background-color:#5a1010; selection-color:#ffd0d0; font-size:11px; }"
        "QHeaderView::section { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "  stop:0 #4a0e0e,stop:1 #330a0a); color:#ff9090; border:none;"
        "  border-bottom:1px solid #6b1a1a; padding:4px 6px; font-weight:bold; }"
        "QTableWidget::item { padding:3px 6px; }"
        "QTableWidget::item:hover { background:#2a0e0e; }"
        "#StatTile { background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "  stop:0 #2a0e0e, stop:1 #1a0707); border:1px solid #6b1a1a; border-radius:10px; }"
        "#TileIkona { font-size:18px; }"
        "#TileEtykieta { color:#9b3333; font-size:9px; font-weight:bold; letter-spacing:2px; }"
        "#TileWartosc { color:#ff6b6b; font-size:26px; font-weight:bold; }"
        "#TileJednostka { color:#c09090; font-size:10px; }"
        "#TileSub { color:#7a4040; font-size:9px; }"
        "#ChartCard { background:#0f0404; border:1px solid #3d1515; border-radius:10px; }"
        "#ChartTitle { color:#f0d0d0; font-size:13px; font-weight:bold; padding:6px 12px 0 12px; }"
        "#InfoBar { background:#150606; border-top:1px solid #3d1515;"
        "  border-radius:8px; padding:4px; }"
        "#InfoLabel { color:#c09090; font-size:10px; letter-spacing:1px; }"
        "#InfoValue { color:#f0d0d0; font-size:11px; font-weight:bold; }"
        "QComboBox { background:#2a0e0e; border:1px solid #7a2020;"
        "  border-radius:6px; padding:4px 10px; color:#f0d0d0; font-size:11px; }"
        "QComboBox:hover { border-color:#c0392b; }"
        "QComboBox::drop-down { border:none; }"
        "QComboBox QAbstractItemView { background:#220d0d; border:1px solid #6b1a1a;"
        "  selection-background-color:#6b1a1a; color:#f0d0d0; }"
        "QProgressBar { border:1px solid #6b1a1a; border-radius:4px;"
        "  background:#2a0e0e; max-height:6px; }"
        "QProgressBar::chunk { background:qlineargradient(x1:0,y1:0,x2:1,y2:0,"
        "  stop:0 #c0392b,stop:1 #e74c3c); border-radius:4px; }"
        "QScrollBar:vertical { background:#0f0404; width:6px; border-radius:3px; }"
        "QScrollBar::handle:vertical { background:#6b1a1a; border-radius:3px; min-height:20px; }"
        "QScrollBar::handle:vertical:hover { background:#9b2c2c; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }"
    );

    // ── Wątek roboczy ─────────────────────────────────────────────────────────
    m_worker = new ApiFetcher(m_api, this);
    // parent = this oznacza że Qt automatycznie usunie m_worker gdy usuniemy MainWindow

    // connect() podłącza sygnały do slotów
    // Gdy wątek emituje sygnał, Qt wywołuje odpowiedni slot w głównym wątku
    // Składnia: connect(nadawca, sygnał, odbiornik, slot)
    connect(m_worker, &ApiFetcher::gotowe_stacje,   this, &MainWindow::onGotowe_stacje);
    connect(m_worker, &ApiFetcher::gotowe_czujniki, this, &MainWindow::onGotowe_czujniki);
    connect(m_worker, &ApiFetcher::gotowe_pomiary,  this, &MainWindow::onGotowe_pomiary);
    connect(m_worker, &ApiFetcher::blad,            this, &MainWindow::onBlad);
    connect(m_worker, &ApiFetcher::brakDanych,      this, &MainWindow::onBrakDanych);

    // ── Główny układ okna ─────────────────────────────────────────────────────
    auto* root    = new QWidget(this);
    auto* rootLay = new QVBoxLayout(root);
    rootLay->setContentsMargins(0, 0, 0, 0);
    rootLay->setSpacing(0);

    rootLay->addWidget(budujNaglowek()); // pasek tytułu na górze

    // Ciało: sidebar po lewej + dashboard po prawej (QHBoxLayout)
    auto* body    = new QWidget();
    auto* bodyLay = new QHBoxLayout(body);
    bodyLay->setContentsMargins(0, 0, 0, 0);
    bodyLay->setSpacing(0);
    bodyLay->addWidget(budujSidebar());
    bodyLay->addWidget(budujDashboard(), 1); // 1 = stretch factor – dashboard zajmuje resztę

    rootLay->addWidget(body, 1);
    setCentralWidget(root); // ustaw jako centralny widget okna
    statusBar()->hide();    // ukryj domyślny pasek statusu Qt (używamy własnego)
}

// ══════════════════════════════════════════════════════════════════════════════
// METODY BUDUJĄCE LAYOUT
// Każda tworzy jeden obszar GUI i zwraca go jako QWidget*.
// Wywoływane raz z konstruktora.
// ══════════════════════════════════════════════════════════════════════════════

QWidget* MainWindow::budujNaglowek() {
    auto* w = new QWidget();
    w->setObjectName("Header"); // dla CSS: #Header { ... }
    w->setFixedHeight(48);      // stała wysokość – pasek nie zmienia rozmiaru

    auto* lay = new QHBoxLayout(w);
    lay->setContentsMargins(16, 0, 16, 0);

    auto* title = new QLabel("MONITOR JAKOŚCI POWIETRZA");
    title->setObjectName("AppTitle");

    m_statusLabel = new QLabel("Gotowy. Wyszukaj stację aby rozpocząć.");
    m_statusLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_statusLabel->setStyleSheet("color:#9b3333; font-size:11px;");

    m_progressBar = new QProgressBar();
    m_progressBar->setRange(0, 0); // range(0,0) = nieskończony spinner
    m_progressBar->setFixedWidth(80);
    m_progressBar->setVisible(false); // ukryty na start, pokazuje się przy pobieraniu

    lay->addWidget(title);
    lay->addStretch(); // odstęp między tytułem a statusem
    lay->addWidget(m_statusLabel);
    lay->addSpacing(10);
    lay->addWidget(m_progressBar);

    return w;
}

QWidget* MainWindow::budujSidebar() {
    auto* w = new QWidget();
    w->setObjectName("Sidebar");
    w->setFixedWidth(260); // stała szerokość sidebaru

    auto* lay = new QVBoxLayout(w);
    lay->setContentsMargins(0, 8, 0, 8);
    lay->setSpacing(0);

    // ── Sekcja wyszukiwania ───────────────────────────────────────────────────
    auto* secSearch = new QLabel("🔍  WYSZUKAJ STACJĘ");
    secSearch->setObjectName("SideSection");
    lay->addWidget(secSearch);

    auto* searchW   = new QWidget();
    auto* searchLay = new QVBoxLayout(searchW);
    searchLay->setContentsMargins(8, 4, 8, 4);
    searchLay->setSpacing(4);

    m_szukanieEdit = new QLineEdit();
    m_szukanieEdit->setPlaceholderText("Miasto lub zostaw puste...");

    auto* btnRow = new QHBoxLayout();
    m_szukajBtn  = new QPushButton("▶  Szukaj");
    m_bazaBtn    = new QPushButton("💾  Z bazy");
    btnRow->addWidget(m_szukajBtn);
    btnRow->addWidget(m_bazaBtn);

    m_stacjeCountLabel = new QLabel("");
    m_stacjeCountLabel->setStyleSheet("color:#7a4040; font-size:10px; padding:0 4px;");

    searchLay->addWidget(m_szukanieEdit);
    searchLay->addLayout(btnRow);
    searchLay->addWidget(m_stacjeCountLabel);
    lay->addWidget(searchW);

    // Podłącz sygnały przycisków do slotów
    connect(m_szukajBtn,   &QPushButton::clicked,        this, &MainWindow::szukajStacje);
    connect(m_bazaBtn,     &QPushButton::clicked,        this, &MainWindow::wczytajZBazy);
    // returnPressed = wciśnięto Enter w polu tekstowym
    connect(m_szukanieEdit, &QLineEdit::returnPressed,   this, &MainWindow::szukajStacje);

    // ── Sekcja listy stacji ───────────────────────────────────────────────────
    auto* secStacje = new QLabel("📍  STACJE");
    secStacje->setObjectName("SideSection");
    lay->addWidget(secStacje);

    m_stacjeTable = new QTableWidget(0, 2); // 0 wierszy, 2 kolumny
    m_stacjeTable->setHorizontalHeaderLabels({"ID", "Stacja / Miasto"});
    m_stacjeTable->setEditTriggers(QAbstractItemView::NoEditTriggers); // tylko odczyt
    m_stacjeTable->setSelectionBehavior(QAbstractItemView::SelectRows); // zaznaczaj wiersze
    // Stretch = kolumna 1 rozciąga się żeby wypełnić dostępną szerokość
    m_stacjeTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_stacjeTable->setColumnWidth(0, 38);
    m_stacjeTable->verticalHeader()->setVisible(false); // ukryj numery wierszy po lewej
    m_stacjeTable->setShowGrid(false);
    connect(m_stacjeTable, &QTableWidget::cellClicked, this, &MainWindow::onStacjaKliknieta);
    lay->addWidget(m_stacjeTable, 2); // stretch factor 2 = tabela zajmuje 2x więcej miejsca

    // Etykieta wybranej stacji
    m_sideStacjaLabel = new QLabel("— wybierz stację —");
    m_sideStacjaLabel->setObjectName("SideStacjaLabel");
    m_sideStacjaLabel->setWordWrap(true);
    lay->addWidget(m_sideStacjaLabel);

    // ── Sekcja listy czujników ────────────────────────────────────────────────
    auto* secCzujniki = new QLabel("⚗️  CZUJNIKI");
    secCzujniki->setObjectName("SideSection");
    lay->addWidget(secCzujniki);

    m_czujnikiTable = new QTableWidget(0, 2);
    m_czujnikiTable->setHorizontalHeaderLabels({"Sym.", "Parametr"});
    m_czujnikiTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_czujnikiTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_czujnikiTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_czujnikiTable->setColumnWidth(0, 52);
    m_czujnikiTable->verticalHeader()->setVisible(false);
    m_czujnikiTable->setShowGrid(false);
    connect(m_czujnikiTable, &QTableWidget::cellClicked, this, &MainWindow::onCzujnikKlikniety);
    lay->addWidget(m_czujnikiTable, 1); // stretch factor 1 = mniejsza niż tabela stacji

    // ── Przyciski akcji ───────────────────────────────────────────────────────
    auto* btnW   = new QWidget();
    auto* btnLay = new QVBoxLayout(btnW);
    btnLay->setContentsMargins(8, 4, 8, 4);
    btnLay->setSpacing(4);

    m_pobierzBtn = new QPushButton("⬇  Pobierz dane pomiarowe");
    m_zapiszBtn  = new QPushButton("💾  Zapisz do bazy");
    m_pobierzBtn->setEnabled(false); // zablokowany – aktywuje się po wyborze czujnika
    m_zapiszBtn->setEnabled(false);  // zablokowany – aktywuje się po pobraniu danych
    m_pobierzBtn->setFixedHeight(32);
    m_zapiszBtn->setFixedHeight(28);

    connect(m_pobierzBtn, &QPushButton::clicked, this, &MainWindow::pobierzPomiary);
    connect(m_zapiszBtn,  &QPushButton::clicked, this, &MainWindow::zapiszPomiary);

    btnLay->addWidget(m_pobierzBtn);
    btnLay->addWidget(m_zapiszBtn);
    lay->addWidget(btnW);

    return w;
}

QWidget* MainWindow::budujDashboard() {
    auto* w   = new QWidget();
    auto* lay = new QVBoxLayout(w);
    lay->setContentsMargins(12, 12, 12, 8);
    lay->setSpacing(10);

    lay->addWidget(budujKafelkiStat()); // rząd 4 kafelków na górze

    // Kafelek z wykresem
    auto* chartCard = new QWidget();
    chartCard->setObjectName("ChartCard");
    auto* chartLay  = new QVBoxLayout(chartCard);
    chartLay->setContentsMargins(0, 0, 0, 0);
    chartLay->setSpacing(0);

    m_chartTitleLabel = new QLabel("Wybierz stację i czujnik, aby zobaczyć dane pomiarowe");
    m_chartTitleLabel->setObjectName("ChartTitle");
    m_chartTitleLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_chartTitleLabel->setFixedHeight(32);

    m_chart = new ChartWidget();
    chartLay->addWidget(m_chartTitleLabel);
    chartLay->addWidget(m_chart, 1); // stretch 1 = wykres zajmuje całą dostępną wysokość

    lay->addWidget(chartCard, 1); // stretch 1 = kafelek wykresu rośnie razem z oknem

    lay->addWidget(budujDolnyPasek());

    return w;
}

QWidget* MainWindow::budujKafelkiStat() {
    auto* w   = new QWidget();
    auto* lay = new QHBoxLayout(w);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(10);

    // Cztery kafelki obok siebie – każdy z ikoną i etykietą
    m_tileMin     = new StatTile("🔻", "Minimum",  w);
    m_tileMax     = new StatTile("🔺", "Maksimum", w);
    m_tileSrednia = new StatTile("📊", "Średnia",  w);
    m_tileTrend   = new StatTile("📈", "Trend",    w);

    lay->addWidget(m_tileMin);
    lay->addWidget(m_tileMax);
    lay->addWidget(m_tileSrednia);
    lay->addWidget(m_tileTrend);

    return w;
}

QWidget* MainWindow::budujDolnyPasek() {
    auto* w = new QWidget();
    w->setObjectName("InfoBar");
    w->setFixedHeight(48);

    auto* lay = new QHBoxLayout(w);
    lay->setContentsMargins(12, 4, 12, 4);
    lay->setSpacing(20);

    // Lambda tworząca jeden "blok info" (etykieta + wartość w pionie)
    // Używamy lambdy bo ta sama struktura powtarza się 3 razy
    auto makeInfo = [](const QString& etk, QLabel*& valLabel) -> QWidget* {
        auto* col = new QWidget();
        auto* l   = new QVBoxLayout(col);
        l->setContentsMargins(0,0,0,0);
        l->setSpacing(0);
        auto* e = new QLabel(etk.toUpper());
        e->setObjectName("InfoLabel");
        valLabel = new QLabel("—"); // domyślna wartość to myślnik
        valLabel->setObjectName("InfoValue");
        l->addWidget(e);
        l->addWidget(valLabel);
        return col;
    };

    lay->addWidget(makeInfo("Stacja",   m_infoStacjaLabel));
    lay->addWidget(makeInfo("Czujnik",  m_infoCzujnikLabel));
    lay->addWidget(makeInfo("Rekordów", m_infoRekordyLabel));

    lay->addStretch(); // przesuń filtr na prawą stronę

    // Filtr zakresu po prawej stronie
    auto* filtrLabel = new QLabel("ZAKRES");
    filtrLabel->setObjectName("InfoLabel");

    m_filtrCombo = new QComboBox();
    m_filtrCombo->addItems({"Ostatnie 24h", "Ostatnie 48h", "Ostatnie 72h", "Wszystkie"});
    m_filtrCombo->setCurrentIndex(1); // domyślnie 48h
    m_filtrCombo->setFixedWidth(130);
    // QOverload potrzebny bo currentIndexChanged ma dwie wersje (z int i QString)
    connect(m_filtrCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onFiltrChanged);

    auto* filtrCol = new QVBoxLayout();
    filtrCol->setSpacing(2);
    filtrCol->addWidget(filtrLabel);
    filtrCol->addWidget(m_filtrCombo);
    lay->addLayout(filtrCol);

    return w;
}

// ══════════════════════════════════════════════════════════════════════════════
// WYPEŁNIANIE TABEL
// ══════════════════════════════════════════════════════════════════════════════

void MainWindow::wypelnijTabeleSstacji(const std::vector<Station>& s) {
    m_stacjeTable->setRowCount(0);             // wyczyść tabelę
    m_stacjeTable->setRowCount((int)s.size()); // ustaw liczbę wierszy

    for (int i = 0; i < (int)s.size(); ++i) {
        auto* idItem = new QTableWidgetItem(QString::number(s[i].id));
        // Qt::UserRole = własne dane przechowywane w komórce (niewidoczne dla użytkownika)
        // Zapisujemy indeks w wektorze m_stacje żeby łatwo go odnaleźć po kliknięciu
        idItem->setData(Qt::UserRole, i);
        idItem->setTextAlignment(Qt::AlignCenter);

        // Dwie linie w jednej komórce: nazwa stacji i miasto
        QString info = QString::fromStdString(s[i].stationName);
        if (!s[i].cityName.empty())
            info += "\n" + QString::fromStdString(s[i].cityName);

        m_stacjeTable->setItem(i, 0, idItem);
        m_stacjeTable->setItem(i, 1, new QTableWidgetItem(info));
        m_stacjeTable->setRowHeight(i, 34); // wyższa wysokość wiersza dla dwóch linii
    }

    m_stacjeCountLabel->setText(QString("  %1 stacji").arg(s.size()));
}

void MainWindow::wypelnijTabeleCzujnikow(const std::vector<Sensor>& c) {
    m_czujnikiTable->setRowCount(0);
    m_czujnikiTable->setRowCount((int)c.size());

    for (int i = 0; i < (int)c.size(); ++i) {
        auto* symItem = new QTableWidgetItem(QString::fromStdString(c[i].paramFormula));
        symItem->setData(Qt::UserRole, i); // zapisz indeks w wektorze m_czujniki
        symItem->setTextAlignment(Qt::AlignCenter);
        symItem->setForeground(QColor("#ff9090")); // symbol na czerwono

        m_czujnikiTable->setItem(i, 0, symItem);
        m_czujnikiTable->setItem(i, 1,
            new QTableWidgetItem(QString::fromStdString(c[i].paramName)));
        m_czujnikiTable->setRowHeight(i, 26);
    }
}

// ══════════════════════════════════════════════════════════════════════════════
// SLOTY – OBSŁUGA STACJI
// ══════════════════════════════════════════════════════════════════════════════

void MainWindow::szukajStacje() {
    if (m_worker->isRunning()) return; // nie uruchamiaj drugiego wątku gdy pierwszy działa

    QString miasto = m_szukanieEdit->text().trimmed(); // trimmed = usuń białe znaki z końców
    setBusy(true, miasto.isEmpty()
            ? "Pobieranie wszystkich stacji..."
            : "Szukam: " + miasto + "...");

    if (miasto.isEmpty())
        m_worker->ustawZadanie(ApiFetcher::Zadanie::StacjeWszystkie);
    else
        m_worker->ustawZadanie(ApiFetcher::Zadanie::StacjeMiasto, miasto);

    m_worker->start(); // uruchom wątek – woła run() w tle
}

void MainWindow::wczytajZBazy() {
    auto stacje = m_baza.wczytajStacje();
    if (stacje.empty()) {
        setStatus("Brak stacji w bazie lokalnej.", "#f39c12"); // żółty
        return;
    }
    m_stacje = stacje;
    wypelnijTabeleSstacji(m_stacje);
    setStatus(QString("Wczytano %1 stacji z bazy lokalnej.").arg(m_stacje.size()));
}

void MainWindow::onGotowe_stacje(const std::vector<Station>& stacje) {
    // Ten slot wywoływany jest w głównym wątku gdy ApiFetcher skończy pobieranie
    setBusy(false);
    m_stacje = stacje;
    if (m_stacje.empty()) {
        setStatus("Nie znaleziono żadnych stacji.", "#f39c12");
        return;
    }
    m_baza.zapiszStacje(m_stacje); // automatyczny zapis do bazy lokalnej
    wypelnijTabeleSstacji(m_stacje);
    setStatus(QString("✔  %1 stacji (zapisano do bazy).").arg(m_stacje.size()));
}

void MainWindow::onStacjaKliknieta(int row, int /*col*/) {
    // Pobierz indeks w wektorze m_stacje z UserRole (zapisaliśmy go przy wypełnianiu)
    auto* item = m_stacjeTable->item(row, 0);
    if (!item) return;
    int idx = item->data(Qt::UserRole).toInt();
    if (idx < 0 || idx >= (int)m_stacje.size()) return;

    m_wybranaStacja = m_stacje[idx];
    m_sideStacjaLabel->setText(
        QString::fromStdString(m_wybranaStacja.stationName) + "\n" +
        QString::fromStdString(m_wybranaStacja.cityName));
    m_infoStacjaLabel->setText(
        QString::fromStdString(m_wybranaStacja.stationName).left(30));

    // Reset – wyczyść stary wykres i kafelki
    m_tileMin->reset(); m_tileMax->reset();
    m_tileSrednia->reset(); m_tileTrend->reset();
    m_chart->clear();
    m_chartTitleLabel->setText("Wybierz czujnik i pobierz dane...");
    m_infoCzujnikLabel->setText("—");
    m_infoRekordyLabel->setText("—");

    // Sprawdź czy czujniki są już w lokalnej bazie
    auto lok = m_baza.wczytajCzujniki(m_wybranaStacja.id);
    if (!lok.empty()) {
        m_czujniki = lok;
        wypelnijTabeleCzujnikow(m_czujniki);
        setStatus(QString("Czujniki z bazy (%1).").arg(m_czujniki.size()));
        return; // mamy dane z bazy – nie pobieraj z internetu
    }

    // Brak w bazie – pobierz z API
    if (m_worker->isRunning()) return;
    setBusy(true, "Pobieranie czujników...");
    m_worker->ustawZadanie(ApiFetcher::Zadanie::Czujniki, "", m_wybranaStacja.id);
    m_worker->start();
}

// ══════════════════════════════════════════════════════════════════════════════
// SLOTY – OBSŁUGA CZUJNIKÓW
// ══════════════════════════════════════════════════════════════════════════════

void MainWindow::onGotowe_czujniki(const std::vector<Sensor>& czujniki) {
    setBusy(false);
    m_czujniki = czujniki;
    m_baza.zapiszCzujniki(m_wybranaStacja.id, m_czujniki);
    wypelnijTabeleCzujnikow(m_czujniki);
    setStatus(QString("✔  %1 czujników.").arg(m_czujniki.size()));
}

void MainWindow::onCzujnikKlikniety(int row, int /*col*/) {
    auto* item = m_czujnikiTable->item(row, 0);
    if (!item) return;
    int idx = item->data(Qt::UserRole).toInt();
    if (idx < 0 || idx >= (int)m_czujniki.size()) return;

    m_wybranyCzujnik = m_czujniki[idx];
    m_pobierzBtn->setEnabled(true); // odblokuj przycisk pobierania

    // Zaktualizuj tytuł wykresu
    m_infoCzujnikLabel->setText(QString::fromStdString(m_wybranyCzujnik.paramFormula));
    m_chartTitleLabel->setText(
        QString::fromStdString(m_wybranyCzujnik.paramName) +
        "  (" + QString::fromStdString(m_wybranyCzujnik.paramFormula) + ")  —  " +
        QString::fromStdString(m_wybranaStacja.stationName));

    // Sprawdź czy pomiary są już w lokalnej bazie
    auto lok = m_baza.wczytajPomiary(m_wybranyCzujnik.id);
    if (lok.has_value()) {
        m_pomiary = lok.value();
        m_zapiszBtn->setEnabled(false); // dane z bazy – nie trzeba zapisywać
        int maxPkt = (m_filtrCombo->currentIndex() == 3) ? 0
                   : (m_filtrCombo->currentIndex() + 1) * 24;
        m_chart->setDane(m_pomiary, maxPkt);
        m_infoRekordyLabel->setText(QString::number(m_pomiary.values.size()));
        odswiezKafelki();
        setStatus("Pomiary z bazy lokalnej. Kliknij 'Pobierz' aby odświeżyć.");
    }
}

// ══════════════════════════════════════════════════════════════════════════════
// SLOTY – OBSŁUGA POMIARÓW
// ══════════════════════════════════════════════════════════════════════════════

void MainWindow::pobierzPomiary() {
    if (m_worker->isRunning()) return;
    setBusy(true, "Pobieranie pomiarów...");
    m_worker->ustawZadanie(ApiFetcher::Zadanie::Pomiary, "", m_wybranyCzujnik.id);
    m_worker->start();
}

void MainWindow::onGotowe_pomiary(const MeasurementData& dane) {
    setBusy(false);
    m_pomiary = dane;
    m_zapiszBtn->setEnabled(true); // odblokuj przycisk zapisu

    int maxPkt = (m_filtrCombo->currentIndex() == 3) ? 0
               : (m_filtrCombo->currentIndex() + 1) * 24;
    m_chart->setDane(m_pomiary, maxPkt); // przekaż dane do wykresu
    m_infoRekordyLabel->setText(QString::number(m_pomiary.values.size()));
    odswiezKafelki(); // przelicz statystyki

    setStatus(QString("✔  %1 rekordów dla %2.")
              .arg(m_pomiary.values.size())
              .arg(QString::fromStdString(m_pomiary.key)));
}

void MainWindow::zapiszPomiary() {
    m_baza.zapiszPomiary(m_pomiary);
    m_zapiszBtn->setEnabled(false); // zablokuj przycisk – dane już zapisane
    setStatus("Pomiary zapisane do bazy lokalnej.");
}

void MainWindow::onFiltrChanged(int idx) {
    if (m_pomiary.values.empty()) return; // brak danych – nic do zrobienia

    // Przelicz liczbę punktów: 24h, 48h, 72h, lub 0 (wszystkie)
    int maxPkt = (idx == 3) ? 0 : (idx + 1) * 24;
    m_chart->setDane(m_pomiary, maxPkt); // odśwież wykres
    odswiezKafelki();                    // odśwież kafelki statystyk
}

// ══════════════════════════════════════════════════════════════════════════════
// KAFELKI STATYSTYK
// ══════════════════════════════════════════════════════════════════════════════

void MainWindow::odswiezKafelki() {
    if (m_pomiary.values.empty()) return;

    // Weź podzbiór danych zgodny z filtrem zakresu
    int idx = m_filtrCombo->currentIndex();
    MeasurementData zakres = m_pomiary;
    if (idx < 3) {
        int maxPkt = (idx + 1) * 24;
        // Ogranicz do maxPkt pierwszych rekordów (są od najnowszych)
        zakres.values = std::vector<MeasurementValue>(
            m_pomiary.values.begin(),
            m_pomiary.values.begin() +
                std::min(maxPkt, (int)m_pomiary.values.size()));
    }

    // Wywołaj analizę – zwraca nullopt gdy brak ważnych danych
    auto wynik = DataAnalyzer::analizuj(zakres);
    if (!wynik) {
        m_tileMin->reset(); m_tileMax->reset();
        m_tileSrednia->reset(); m_tileTrend->reset();
        return;
    }

    const auto& w   = *wynik; // dereferencja optional
    QString     jed = "μg/m³";

    // Zaktualizuj każdy kafelek
    m_tileMin->setValue(QString::number(w.minimum, 'f', 1));
    m_tileMin->setUnit(jed);
    m_tileMin->setSub(QString::fromStdString(w.dataMinimum).left(16));

    m_tileMax->setValue(QString::number(w.maximum, 'f', 1));
    m_tileMax->setUnit(jed);
    m_tileMax->setSub(QString::fromStdString(w.dataMaximum).left(16));

    m_tileSrednia->setValue(QString::number(w.srednia, 'f', 1));
    m_tileSrednia->setUnit(jed);
    m_tileSrednia->setSub(QString("z %1 pomiarów").arg(w.liczbaWartosci));

    m_tileTrend->setValue(QString::fromStdString(w.opisTrendu));
    m_tileTrend->setUnit("");
    m_tileTrend->setSub(QString("wsp. %1").arg(w.trend, 0, 'f', 3));
}

// ══════════════════════════════════════════════════════════════════════════════
// HELPERS – STATUS I BUSY
// ══════════════════════════════════════════════════════════════════════════════

void MainWindow::setStatus(const QString& msg, const QString& kolor) {
    m_statusLabel->setText(msg);
    m_statusLabel->setStyleSheet(QString("color:%1; font-size:11px;").arg(kolor));
}

void MainWindow::setBusy(bool busy, const QString& msg) {
    m_progressBar->setVisible(busy); // pokaż/ukryj spinner

    // Zablokuj przyciski podczas pobierania – nie można klikać "Szukaj" dwa razy
    m_szukajBtn->setEnabled(!busy);
    m_bazaBtn->setEnabled(!busy);
    // Pobierz = odblokuj tylko gdy nie jest zajęty i wybrano czujnik
    m_pobierzBtn->setEnabled(!busy && m_wybranyCzujnik.id != 0);

    if (!msg.isEmpty()) setStatus(msg, "#c09090");

    // processEvents() odświeża GUI natychmiast – bez tego spinner mógłby się nie pojawić
    // bo Qt przetwarza zdarzenia dopiero gdy główna pętla jest wolna
    QApplication::processEvents();
}

void MainWindow::onBlad(const QString& msg) {
    setBusy(false);
    setStatus("❌  " + msg, "#e74c3c"); // czerwony kolor błędu
}

void MainWindow::onBrakDanych(const QString& /*msg*/) {
    setBusy(false);
    // HTTP 400 = stacja archiwalna – żółty komunikat, nie czerwony błąd
    m_czujnikiTable->setRowCount(0); // wyczyść tabelę czujników
    m_sideStacjaLabel->setText(m_sideStacjaLabel->text() + "\n⚠ Brak aktywnych danych");
    setStatus("⚠  Stacja archiwalna – brak aktywnych czujników.", "#f39c12"); // żółty
}
