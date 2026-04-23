================================================================
  MONITOR JAKOŚCI POWIETRZA
  Projekt zaliczeniowy z Języków Programowania Obiektowego
  Rok akademicki 2025/2026
================================================================

O PROJEKCIE
-----------
Aplikacja w C++ do monitorowania jakości powietrza w Polsce.
Dane pobierane są na żywo z API Głównego Inspektoratu Ochrony
Środowiska (GIOŚ) i wyświetlane w przejrzystym interfejsie
graficznym z wykresem i analizą statystyczną.

Co potrafi:
  - Wyszukiwać stacje pomiarowe w całej Polsce lub konkretnym mieście
  - Pobierać listę czujników dla wybranej stacji
  - Wyświetlać dane pomiarowe na wykresie liniowym
  - Liczyć minimum, maksimum, średnią i trend
  - Zapisywać pobrane dane do lokalnej bazy JSON
    (żeby nie pobierać za każdym razem od nowa)
  - Obsługiwać sytuacje gdy nie ma internetu
    (automatycznie wczytuje dane z lokalnej bazy)

Użyte technologie: C++, Qt, libcurl, nlohmann/json,
                   Google Test, Doxygen


================================================================
  CZEGO POTRZEBUJESZ ZANIM ZACZNIESZ
================================================================

Zanim zbudujesz projekt, upewnij się że masz zainstalowane:

1. Visual Studio 2022 lub nowszy
   (z komponentem "Desktop development with C++")

2. CMake
   https://cmake.org/download/

3. Git
   https://git-scm.com/

4. Qt 6.11 lub nowszy
   https://www.qt.io/download
   Przy instalacji wybierz: Qt 6.x -> MSVC 2022 64-bit

5. vcpkg + libcurl
   Otwórz PowerShell jako administrator i wpisz:

     git clone https://github.com/microsoft/vcpkg C:\vcpkg
     C:\vcpkg\bootstrap-vcpkg.bat
     C:\vcpkg\vcpkg install curl:x64-windows


================================================================
  BUDOWANIE PROJEKTU
================================================================

Otwórz PowerShell, przejdź do folderu projektu i wpisz
po kolei:

  cd C:\Users\Bartek\Desktop\monitor_powietrza_5
  mkdir build
  cd build

  cmake .. `
    -DCMAKE_PREFIX_PATH=C:\Qt\6.11.0\msvc2022_64 `
    -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake

  cmake --build . --config Release

Pierwsze budowanie trwa dłużej (kilka minut) bo CMake
pobiera automatycznie nlohmann/json i Google Test z internetu.
Kolejne budowania są już szybkie.

Jeśli masz inną wersję Qt niż 6.11.0, zmień ścieżkę w
-DCMAKE_PREFIX_PATH na właściwą, np. C:\Qt\6.7.3\msvc2022_64


================================================================
  URUCHAMIANIE APLIKACJI
================================================================

Po zbudowaniu pliki exe znajdziesz w build\Release\.

Wersja z interfejsem graficznym (Qt):

  cd C:\Users\Bartek\Desktop\monitor_powietrza_5\build\Release
  .\monitor_gui.exe

Jeśli przy pierwszym uruchomieniu wyskoczy błąd o brakującym
Qt6Widgets.dll, wpisz raz to polecenie:

  C:\Qt\6.11.0\msvc2022_64\bin\windeployqt.exe monitor_gui.exe

Po tym monitor_gui.exe będzie działał normalnie.

Wersja konsolowa (bez GUI, tylko terminal):

  .\monitor.exe


================================================================
  URUCHAMIANIE TESTÓW JEDNOSTKOWYCH
================================================================

Projekt ma 26 testów automatycznych sprawdzających poprawność
analizy danych, zapisu/odczytu bazy JSON i serializacji modeli.

Żeby je uruchomić:

  cd C:\Users\Bartek\Desktop\monitor_powietrza_5\build

  .\Release\monitor_testy.exe --gtest_color=yes

Powinno pojawić się:

  [==========] Running 26 tests from 6 test suites.
  [  PASSED  ] 26 tests.

Możesz też użyć CTest:

  ctest --output-on-failure


================================================================
  GENEROWANIE DOKUMENTACJI
================================================================

Projekt ma pełną dokumentację generowaną przez Doxygen
ze specjalnych komentarzy w kodzie.

Zainstaluj Doxygen jeśli jeszcze nie masz:
  https://www.doxygen.nl/download.html

Potem w PowerShell:

  cd C:\Users\Bartek\Desktop\monitor_powietrza_5\build

  cmake .. `
    -DBUILD_DOCS=ON `
    -DCMAKE_PREFIX_PATH=C:\Qt\6.11.0\msvc2022_64 `
    -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake

  cmake --build . --target docs

  start ..\docs\html\index.html

Otworzy się strona z dokumentacją wszystkich klas i metod.


================================================================
  PRZEBUDOWANIE PO ZMIANACH W KODZIE
================================================================

Jeśli zmieniłeś coś w kodzie i chcesz to zbudować od nowa,
wystarczy samo:

  cd C:\Users\Bartek\Desktop\monitor_powietrza_5\build
  cmake --build . --config Release

Nie musisz za każdym razem robić cmake .. od nowa,
chyba że zmieniałeś CMakeLists.txt.

Jeśli coś się posypało i chcesz zacząć od czystej kartki:

  cd C:\Users\Bartek\Desktop\monitor_powietrza_5\build
  Remove-Item * -Recurse -Force

I wróć do sekcji "Budowanie projektu" wyżej.


================================================================
  STRUKTURA PROJEKTU
================================================================

  monitor_powietrza_5/
  ├── CMakeLists.txt          <- konfiguracja budowania
  ├── Doxyfile                <- konfiguracja dokumentacji
  ├── README.txt              <- ten plik
  ├── src/
  │   ├── main.cpp            <- punkt wejścia (konsola)
  │   ├── main_gui.cpp        <- punkt wejścia (GUI)
  │   ├── api/
  │   │   └── GiosApiClient   <- komunikacja z API GIOŚ
  │   ├── models/
  │   │   ├── Station         <- model stacji pomiarowej
  │   │   ├── Sensor          <- model czujnika
  │   │   └── Measurement     <- model danych pomiarowych
  │   ├── database/
  │   │   └── JsonDatabase    <- lokalna baza danych (plik JSON)
  │   ├── analysis/
  │   │   └── DataAnalyzer    <- min, max, średnia, trend
  │   ├── chart/
  │   │   └── ConsoleChart    <- wykres ASCII (wersja konsolowa)
  │   ├── ui/
  │   │   └── ConsoleUI       <- interfejs konsolowy
  │   └── gui/
  │       ├── MainWindow      <- główne okno Qt (dashboard)
  │       └── ChartWidget     <- wykres liniowy (Qt/QPainter)
  └── tests/
      ├── test_DataAnalyzer   <- testy analizy danych
      ├── test_JsonDatabase   <- testy bazy danych
      └── test_Models         <- testy serializacji JSON

================================================================
