import os
import re
import subprocess
import sys
import matplotlib.pyplot as plt

CPP_SOURCE = "main.cpp"
EXECUTABLE = "./pi_calc.exe"

# Konfiguracja testow:
# klucz   -> liczba podprzedzialow calki (N)
# wartosc -> minimalna liczba watkow, od ktorej uruchamiamy obliczenia
#            (zabezpieczenie, zeby 1 watek nie dostal miliarda iteracji)
TESTS_CONFIG = {
    100_000_000: 1,     # uruchomi sie dla watkow 1..50
    1_000_000_000: 4,   # uruchomi sie dla watkow 4..50 (pomija 1-3)
    3_000_000_000: 8,   # uruchomi sie dla watkow 8..50 (pomija 1-7)
}

MAX_THREADS = 50


def ensure_compiled():
    """Kompiluje program C++ z optymalizacja -O3, jesli plik wykonywalny nie istnieje."""
    if not os.path.exists(EXECUTABLE):
        if not os.path.exists(CPP_SOURCE):
            print(f"Blad: Nie znaleziono pliku {CPP_SOURCE} ani {EXECUTABLE}.")
            sys.exit(1)
        print(f"Kompilowanie {CPP_SOURCE} z flaga -O3...")
        subprocess.run(
            ["g++", "-std=c++17", "-O3", "-pthread", CPP_SOURCE, "-o", EXECUTABLE],
            check=True,
        )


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

    # Wyciagniecie czasu z linii: "Czas obliczen        : 0.123456 s (...)"
    match = re.search(r"Czas obliczen\s*:\s*([0-9.eE+-]+)\s*s", process.stdout)
    if not match:
        raise RuntimeError(
            f"Nie udalo sie odczytac czasu z wyjscia programu:\n{process.stdout}"
        )

    return float(match.group(1))


def main():
    ensure_compiled()

    threads_axis = list(range(1, MAX_THREADS + 1))
    results = {}

    for steps, min_threads in TESTS_CONFIG.items():
        steps_label = f"{steps:,}".replace(",", " ")
        print(f"\n=== Testy dla N = {steps_label} (od {min_threads} do {MAX_THREADS} watkow) ===")
        times_for_steps = []

        for t in threads_axis:
            if t < min_threads:
                # None sprawia, ze wykres dla tej serii zacznie sie dopiero od min_threads
                times_for_steps.append(None)
                continue

            elapsed = run_cpp_program(steps, t)
            times_for_steps.append(elapsed)
            print(f"Watki: {t:2d} | Czas: {elapsed:.6f} s")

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