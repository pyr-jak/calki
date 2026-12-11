#include <iostream>
#include <vector>
#include <thread>
#include <chrono>
#include <iomanip>
#include <cmath>

int main() {
    long long num_steps = 0;
    int num_threads = 0;

    // Pobieranie danych od uzytkownika
    std::cout << "Podaj liczbe podprzedzialow calkowania (np. 100000000): ";
    if (!(std::cin >> num_steps) || num_steps <= 0) {
        std::cerr << "Blad: Liczba podprzedzialow musi byc dodatnia liczba calkowita.\n";
        return 1;
    }

    std::cout << "Podaj liczbe watkow (od 1 do 50): ";
    if (!(std::cin >> num_threads) || num_threads < 1 || num_threads > 50) {
        std::cerr << "Blad: Liczba watkow musi byc liczba calkowita z przedzialu od 1 do 50.\n";
        return 1;
    }

    // Zabezpieczenie: nie tworzymy wiecej watkow niz podprzedzialow
    if (num_threads > num_steps) {
        num_threads = static_cast<int>(num_steps);
    }

    // Szerokosc pojedynczego prostokata (kroku calkowania)
    const long double step = 1.0L / static_cast<long double>(num_steps);

    // Wektor przechowujacy wyniki czastkowe dla kazdego watku
    std::vector<long double> partial_sums(num_threads, 0.0L);

    // Wektor obiektow reprezentujacych watki
    std::vector<std::thread> threads;
    threads.reserve(num_threads);

    // Wyrazenie lambda definiujace funkcje podcalkowa f(x) = 4 / (1 + x^2)
    auto func = [](long double x) -> long double {
        return 4.0L / (1.0L + x * x);
    };

    // Start pomiaru czasu obliczen
    auto start_time = std::chrono::steady_clock::now();

    // Podzial pracy i uruchomienie watkow
    long long chunk_size = num_steps / num_threads;
    long long remainder = num_steps % num_threads;
    long long current_start = 0;

    for (int t = 0; t < num_threads; ++t) {
        // Rozdzielenie reszty z dzielenia po 1 elemencie dla pierwszych watkow
        long long current_end = current_start + chunk_size + (t < remainder ? 1 : 0);

        // Uruchomienie watku z wykorzystaniem wyrazenia lambda
        threads.emplace_back([&, t, current_start, current_end]() {
            long double local_sum = 0.0L;
            for (long long i = current_start; i < current_end; ++i) {
                // Punkt srodkowy i-tego podprzedzialu
                long double x = (static_cast<long double>(i) + 0.5L) * step;
                local_sum += func(x);
            }
            // Zapis wyniku czastkowego do komorki przypisanej wylacznie temu watkowi
            partial_sums[t] = local_sum;
        });

        current_start = current_end;
    }

    // Oczekiwanie na zakonczenie pracy wszystkich watkow
    for (auto& th : threads) {
        if (th.joinable()) {
            th.join();
        }
    }

    // Sumowanie wynikow czastkowych i przemnozenie przez szerokosc kroku
    long double total_sum = 0.0L;
    for (long double s : partial_sums) {
        total_sum += s;
    }
    long double pi_approx = total_sum * step;

    // Koniec pomiaru czasu obliczen
    auto end_time = std::chrono::steady_clock::now();
    std::chrono::duration<double> elapsed_seconds = end_time - start_time;

    // Wypisanie wynikow na ekran terminala z precyzja do 50 miejsc po przecinku
    const long double pi_ref = 3.14159265358979323846264338327950288419716939937510L;
    std::cout << std::fixed << std::setprecision(50);
    std::cout << "\n--- WYNIKI OBLICZEN ---\n";
    std::cout << "Obliczona wartosc PI : " << pi_approx << "\n";
    std::cout << "Wartosc referencyjna : " << pi_ref << "\n";
    std::cout << "Blad bezwzgledny     : " << std::abs(pi_approx - pi_ref) << "\n";
    std::cout << std::setprecision(6);
    std::cout << "Czas obliczen        : " << elapsed_seconds.count() << " s ("
              << elapsed_seconds.count() * 1000.0 << " ms)\n";

    return 0;
}