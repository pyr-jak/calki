#include <algorithm>
#include <chrono>
#include <cmath>
#include <exception>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

// Sprawdzamy caly wpis, wiec np. "2.5" i "2abc" sa odrzucane.
bool parse_integer(const std::string& text, long long minimum,
                   long long maximum, long long& value) {
    std::istringstream input(text);
    long long parsed = 0;
    if (!(input >> parsed)) {
        return false;
    }
    input >> std::ws;
    if (!input.eof() || parsed < minimum || parsed > maximum) {
        return false;
    }
    value = parsed;
    return true;
}

bool read_integer(const char* prompt, long long minimum, long long maximum,
                  long long& value, long long default_value = 0) {
    for (;;) {
        std::cout << prompt;
        std::string text;
        if (!std::getline(std::cin, text)) {
            return false;
        }
        if (text.empty() && default_value >= minimum && default_value <= maximum) {
            value = default_value;
            return true;
        }
        if (parse_integer(text, minimum, maximum, value)) {
            return true;
        }
        std::cerr << "Blad: podaj cala liczbe z zakresu " << minimum
                  << " - " << maximum << ".\n";
    }
}

template <typename Real>
void calculate_pi(long long num_steps, int requested_threads) {
    // Ograniczamy liczbe pracujacych watkow tylko dla bardzo malego N.
    const int num_threads = static_cast<int>(
        std::min(num_steps, static_cast<long long>(requested_threads)));
    const Real step = Real{1} / static_cast<Real>(num_steps);
    const long long chunk_size = num_steps / num_threads;
    const long long remainder = num_steps % num_threads;

    std::vector<Real> partial_sums(static_cast<std::size_t>(num_threads), Real{0});
    std::vector<std::thread> threads;
    threads.reserve(static_cast<std::size_t>(num_threads - 1));

    // PI = calka od 0 do 1 z funkcji 4 / (1 + x*x).
    const auto func = [](Real x) noexcept -> Real {
        return Real{4} / (Real{1} + x * x);
    };

    const auto sum_range = [&](long long begin, long long end) noexcept -> Real {
        if constexpr (std::numeric_limits<Real>::digits >
                      std::numeric_limits<double>::digits) {
            // Dla rozszerzonego long double prosta petla byla szybsza w pomiarach.
            Real sum = 0;
            for (long long i = begin; i < end; ++i) {
                const Real x = (static_cast<Real>(i) + Real{0.5}) * step;
                sum += func(x);
            }
            return sum;
        } else {
            // Cztery niezalezne sumy ograniczaja zaleznosci kolejnych dodawan.
            // Kompilator moze tez wykorzystac instrukcje SIMD dla double.
            Real sum0 = 0;
            Real sum1 = 0;
            Real sum2 = 0;
            Real sum3 = 0;
            long long i = begin;
            for (; end - i >= 4; i += 4) {
                const Real index = static_cast<Real>(i);
                sum0 += func((index + Real{0.5}) * step);
                sum1 += func((index + Real{1.5}) * step);
                sum2 += func((index + Real{2.5}) * step);
                sum3 += func((index + Real{3.5}) * step);
            }
            Real sum = (sum0 + sum1) + (sum2 + sum3);
            // Obsluga ostatnich 0-3 podprzedzialow.
            for (; i < end; ++i) {
                const Real x = (static_cast<Real>(i) + Real{0.5}) * step;
                sum += func(x);
            }
            return sum;
        }
    };

    const auto start_time = std::chrono::steady_clock::now();
    const long long first_end = chunk_size + (remainder > 0 ? 1 : 0);
    long long current_start = first_end;

    // Watek glowny tez liczy: tworzymy tylko T-1 dodatkowych watkow.
    // Dla T=1 cala praca odbywa sie bez tworzenia dodatkowego watku.
    try {
        for (int t = 1; t < num_threads; ++t) {
            const long long current_end =
                current_start + chunk_size + (t < remainder ? 1 : 0);
            threads.emplace_back([&, t, current_start, current_end]() noexcept {
                partial_sums[static_cast<std::size_t>(t)] =
                    sum_range(current_start, current_end);
            });
            current_start = current_end;
        }
    } catch (...) {
        // Nie pozostawiamy aktywnych std::thread, gdy tworzenie watku zawiedzie.
        for (auto& thread : threads) {
            thread.join();
        }
        throw;
    }

    partial_sums[0] = sum_range(0, first_end);
    for (auto& thread : threads) {
        thread.join();
    }

    // Kolejnosc laczenia wynikow jest stala dla danej liczby watkow.
    Real total_sum = 0;
    for (Real sum : partial_sums) {
        total_sum += sum;
    }
    const Real pi_approx = total_sum * step;
    const auto end_time = std::chrono::steady_clock::now();
    const std::chrono::duration<double> elapsed = end_time - start_time;

    constexpr long double pi_ref =
        3.14159265358979323846264338327950288419716939937510L;
    const long double error = std::abs(static_cast<long double>(pi_approx) - pi_ref);
    std::cout << "\n--- WYNIKI OBLICZEN ---\n"
              << "Podprzedzialy       : " << num_steps << '\n'
              << "Watki pracujace     : " << num_threads << '\n'
              << "Tryb                : "
              << (std::is_same_v<Real, double> ? "double" : "long double")
              << '\n';
    if (num_threads != requested_threads) {
        std::cout << "Liczbe watkow ograniczono do liczby podprzedzialow.\n";
    }
    // Liczba wyswietlanych cyfr wynika z mozliwosci typu, nie z liczby iteracji.
    std::cout << std::defaultfloat
              << std::setprecision(std::numeric_limits<Real>::digits10)
              << "Obliczona wartosc PI : " << pi_approx << '\n'
              << std::setprecision(std::numeric_limits<long double>::digits10)
              << "Wartosc referencyjna : " << pi_ref << '\n'
              << std::scientific << std::setprecision(3)
              << "Blad bezwzgledny     : " << error << '\n'
              << std::fixed << std::setprecision(6)
              << "Czas obliczen        : " << elapsed.count() << " s ("
              << elapsed.count() * 1000.0 << " ms)\n";
}

int main(int argc, char* argv[]) {
    long long num_steps = 0;
    long long thread_input = 0;
    long long mode = 1;

    // Opcjonalne argumenty ulatwiaja wykonywanie serii pomiarow.
    // pi.exe N T [1|2], gdzie 1 = double, 2 = long double.
    if (argc != 1) {
        if (argc < 3 || argc > 4 ||
            !parse_integer(argv[1], 1, std::numeric_limits<long long>::max(), num_steps) ||
            !parse_integer(argv[2], 1, 50, thread_input) ||
            (argc == 4 && !parse_integer(argv[3], 1, 2, mode))) {
            std::cerr << "Uzycie: pi.exe N T [tryb]\n"
                      << "N: dodatnia liczba podprzedzialow; T: od 1 do 50.\n"
                      << "Tryb: 1 = double (domyslny), 2 = long double.\n";
            return 1;
        }
    } else {
        const unsigned int cpu_threads = std::thread::hardware_concurrency();
        std::cout << "Obliczanie PI metoda prostokatow z punktem srodkowym.\n";
        if (cpu_threads != 0) {
            std::cout << "Watki sprzetowe wykryte przez system: " << cpu_threads << '\n';
        }
        if (!read_integer("Podaj liczbe podprzedzialow (np. 100000000): ",
                          1, std::numeric_limits<long long>::max(), num_steps) ||
            !read_integer("Podaj liczbe watkow (1-50): ", 1, 50, thread_input) ||
            !read_integer("Tryb: 1 = double (szybki), 2 = long double [Enter = 1]: ",
                          1, 2, mode, 1)) {
            std::cerr << "\nNie podano kompletu danych.\n";
            return 1;
        }
    }

    try {
        if (mode == 2) {
            if (std::numeric_limits<long double>::digits ==
                std::numeric_limits<double>::digits) {
                std::cout << "Uwaga: w tym kompilatorze long double ma taka sama "
                             "precyzje jak double.\n";
            }
            calculate_pi<long double>(num_steps, static_cast<int>(thread_input));
        } else {
            calculate_pi<double>(num_steps, static_cast<int>(thread_input));
        }
    } catch (const std::exception& error) {
        std::cerr << "Blad podczas obliczen lub tworzenia watkow: "
                  << error.what() << '\n';
        return 1;
    }
    return 0;
}
