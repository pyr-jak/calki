## @file benchmark.py
# @brief Automatyzacja pomiarów programu C++ i rysowanie wykresu w Matplotlib.
# @author Jakub Pyrdoł
#
# @details Dla trzech wartości N skrypt uruchamia program kolejno z liczbą
# wątków od 1 do 50, czyli wykonuje 150 konfiguracji w jednej serii.
# Przekazuje parametry przez standardowe wejście procesu i odczytuje czas
# obliczeń z jego wyjścia. Całkę oblicza C++, a nie skrypt Pythona.
# Wykres ma trzy linie: oś X oznacza wątki, a oś Y czas w sekundach.
#
# @par Wymagania i uruchamianie
# Python 3, pakiet Matplotlib oraz gotowy program C++ lub kompilator g++.
# Skrypt należy uruchomić z katalogu zawierającego kod lub plik wykonywalny.
# @code{.sh}
# python -m pip install matplotlib
# python benchmark.py
# @endcode
#
# @note Każda konfiguracja jest mierzona jeden raz w obrębie serii.
# Skrypt nie zapisuje CSV, nie wykonuje rozgrzewki ani nie oblicza median.

import os
import re
import shutil
import subprocess
import sys
import matplotlib.pyplot as plt

## @brief Nazwa źródła C++ używanego przy automatycznej kompilacji.
# @details Ścieżka jest względna wobec bieżącego katalogu roboczego.
CPP_SOURCE = "main.cpp"
## @brief Ścieżka programu uruchamianego podczas pomiarów.
# @details W Windows używany jest pi_calc.exe, w pozostałych systemach ./pi_calc.
EXECUTABLE = "pi_calc.exe" if os.name == "nt" else "./pi_calc"

# Lista liczb podprzedzialow calki - kazda seria przetestuje watki od 1 do 50
## @brief Trzy liczby podprzedziałów całkowania testowane w benchmarku.
# @details Dla każdej wartości wykonywany jest pełny zakres 1..MAX_THREADS.
STEPS_LIST = [
    100_000_000,
    1_000_000_000,
    3_000_000_000,
]

## @brief Największa liczba wątków testowana dla każdej wartości N.
MAX_THREADS = 50


## @brief Zapewnia dostępność programu C++, kompilując go w razie potrzeby.
#
# @details Jeśli EXECUTABLE istnieje, funkcja kończy się bez kompilacji.
# W przeciwnym razie sprawdza źródło CPP_SOURCE i obecność g++ w PATH,
# po czym buduje program z opcjami -std=c++17 -O3 -pthread.
# Komunikaty diagnostyczne są wypisywane na standardowe wyjście.
#
# @return Brak wartości zwracanej (None).
# @exception SystemExit Kod 1, gdy brak źródła programu albo kompilatora.
# @exception subprocess.CalledProcessError Gdy kompilator zwróci niezerowy kod.
# @exception OSError Gdy system nie może uruchomić procesu kompilatora.
# @warning Istniejący program nie jest porównywany ze źródłem pod względem
# aktualności. Po zmianie kodu należy go samodzielnie przebudować lub usunąć.
def ensure_compiled():
    """Kompiluje program C++ z optymalizacja -O3, jesli plik wykonywalny nie istnieje."""
    if os.path.exists(EXECUTABLE):
        return

    if not os.path.exists(CPP_SOURCE):
        print(f"Blad: Nie znaleziono pliku {CPP_SOURCE} ani {EXECUTABLE}.")
        sys.exit(1)

    if shutil.which("g++") is None:
        print("Blad: Nie znaleziono kompilatora 'g++' w zmiennej PATH.")
        print("Umiesc skompilowany plik 'pi_calc.exe' w tym folderze.")
        sys.exit(1)

    print(f"Kompilowanie {CPP_SOURCE} z flaga -O3...")
    subprocess.run(
        ["g++", "-std=c++17", "-O3", "-pthread", CPP_SOURCE, "-o", EXECUTABLE],
        check=True,
    )


## @brief Wykonuje jeden pomiar i zwraca czas podany przez program C++.
#
# @details Uruchamia EXECUTABLE i przekazuje na stdin dwie liczby,
# każdą zakończoną znakiem nowej linii. Przechwytuje wyjście procesu,
# a następnie wyszukuje wyrażeniem regularnym etykietę "Czas obliczen"
# i wartość zakończoną jednostką s. Nie mierzy całego czasu istnienia procesu.
#
# @param num_steps Liczba podprzedziałów całkowania; oczekiwana dodatnia liczba całkowita.
# @param num_threads Liczba wątków; oczekiwana liczba całkowita od 1 do 50.
# @return Czas obliczeń w sekundach jako float, odczytany z wyjścia programu.
# @exception subprocess.CalledProcessError Gdy program zwróci niezerowy kod wyjścia.
# @exception OSError Gdy system nie może uruchomić pliku wykonywalnego.
# @exception RuntimeError Gdy w wyjściu nie znaleziono oczekiwanego czasu.
# @note Sprawdzenie poprawności danych wejściowych wykonuje program C++.
# Zmiana jego komunikatu czasu wymaga dostosowania wyrażenia regularnego.
def run_cpp_program(num_steps: int, num_threads: int) -> float:
    """Uruchamia program C++, podaje parametry na stdin i zwraca czas w sekundach."""
    payload = f"{num_steps}\n{num_threads}\n"
    process = subprocess.run(
        [EXECUTABLE],
        input=payload,
        text=True,
        capture_output=True,
        check=True,
    )

    match = re.search(r"Czas obliczen\s*:\s*([0-9.eE+-]+)\s*s", process.stdout)
    if not match:
        raise RuntimeError(
            f"Nie udalo sie odczytac czasu z wyjscia programu:\n{process.stdout}"
        )

    return float(match.group(1))


## @brief Przeprowadza pełną serię pomiarową i tworzy wykres trzech przebiegów.
#
# @details Wywołuje ensure_compiled(), a następnie dla każdego N z STEPS_LIST
# uruchamia run_cpp_program() z T od 1 do MAX_THREADS. Czasy przechowuje
# w słowniku results i wypisuje postęp w terminalu. Matplotlib rysuje po
# jednej linii dla każdego N, dodaje opisy osi, legendę i siatkę.
# Wykres zapisuje w bieżącym katalogu jako wykres_pi.png z rozdzielczością
# 150 dpi, po czym wyświetla go przez plt.show().
#
# @return Brak wartości zwracanej (None).
# @note Przy domyślnej konfiguracji wykonywanych jest 3 * 50 = 150 uruchomień.
# @warning Kolejny przebieg nadpisuje obraz wykresu. Błędy kompilacji,
# uruchamiania, odczytu czasu lub zapisu wykresu nie są tutaj przechwytywane;
# mogą przerwać wykonanie przed ukończeniem całej serii.
def main():
    ensure_compiled()

    threads_axis = list(range(1, MAX_THREADS + 1))
    results = {}

    for steps in STEPS_LIST:
        steps_label = f"{steps:,}".replace(",", " ")
        print(f"\n=== Testy dla N = {steps_label} (od 1 do {MAX_THREADS} watkow) ===")
        times_for_steps = []

        for t in threads_axis:
            elapsed = run_cpp_program(steps, t)
            times_for_steps.append(elapsed)
            print(f"Watki: {t:2d} | Czas: {elapsed:.6f} s", flush=True)

        results[steps] = times_for_steps

    # Rysowanie wykresu
    plt.figure(figsize=(12, 6))

    for steps, times in results.items():
        steps_label = f"{steps:,}".replace(",", " ")
        plt.plot(
            threads_axis,
            times,
            marker="o",
            markersize=3.5,
            linewidth=1.8,
            label=f"N = {steps_label}",
        )

    plt.title("Czas obliczania liczby PI w zaleznosci od liczby watkow")
    plt.xlabel("Liczba watkow")
    plt.ylabel("Czas obliczen [s]")
    plt.xticks(range(0, MAX_THREADS + 1, 2))
    plt.grid(True, linestyle="--", alpha=0.6)
    plt.legend(title="Liczba podprzedzialow")
    plt.tight_layout()

    output_file = "wykres_pi.png"
    plt.savefig(output_file, dpi=150)
    print(f"\nZapisano wykres do pliku: {output_file}")
    plt.show()


if __name__ == "__main__":
    main()