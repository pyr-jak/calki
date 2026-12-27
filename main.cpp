/**
 * @file main.cpp
 * @brief Wielowątkowe przybliżanie liczby pi przez całkowanie numeryczne.
 * @author Jakub Pyrdoł
 *
 * @details Program oblicza całkę z funkcji f(x) = 4 / (1 + x*x)
 * na przedziale [0, 1] metodą prostokątów z punktem środkowym.
 * Użytkownik podaje liczbę podprzedziałów N i liczbę wątków T.
 * Obliczenia wykonują wątki std::thread, a czas mierzy steady_clock.
 * Program korzysta z biblioteki standardowej C++ i wyrażeń lambda.
 *
 * @par Wymagania
 * Kompilator C++17 z obsługą std::thread. Przykład kompilacji GCC:
 * @code{.sh}
 * g++ -std=c++17 -O3 -pthread main.cpp -o pi_calc
 * @endcode
 * W Windows plik wykonywalny dla skryptu pomiarowego nazywa się pi_calc.exe.
 */

#include <iostream>
#include <vector>
#include <thread>
#include <chrono>
#include <iomanip>
#include <cmath>

/**
 * @brief Pobiera parametry, oblicza przybliżenie pi i wypisuje czas działania.
 *
 * @details Po odczycie dodatniego N i liczby wątków od 1 do 50 program
 * wyznacza krok h = 1/N. Dla każdego indeksu i z zakresu [0, N)
 * oblicza x_i = (i + 0.5) * h i sumuje wartości 4 / (1 + x_i*x_i).
 * Przybliżeniem pi jest otrzymana suma pomnożona przez h.
 *
 * @par Dane wejściowe
 * Ze standardowego wejścia odczytywane są kolejno liczba podprzedziałów
 * typu long long oraz liczba wątków typu int. Gdy T > N, liczba wątków
 * roboczych zostaje zmniejszona do N, aby uniknąć pustych zakresów.
 *
 * @par Podział pracy i synchronizacja
 * Każdy wątek otrzymuje rozłączny zakres indeksów [current_start, current_end).
 * Pierwsze N % T wątków dostaje o jeden indeks więcej. Indeks wątku
 * i granice zakresu są przechwytywane przez wartość. Lambda podcałkowa
 * przyjmuje x typu long double i zwraca wartość funkcji w tym punkcie.
 * Każdy wątek używa lokalnego sumatora i zapisuje wynik do własnego
 * elementu partial_sums. Wątek główny sumuje wyniki dopiero po join().
 * Wektor nie zmienia rozmiaru podczas pracy, więc wspólny muteks sumatora
 * nie jest potrzebny.
 *
 * @par Wynik i pomiar czasu
 * Na standardowe wyjście trafiają przybliżenie pi, wartość odniesienia,
 * błąd bezwzględny oraz czas w sekundach i milisekundach. Pomiar obejmuje
 * utworzenie wątków, ich obliczenia, oczekiwanie i redukcję wyników.
 * Nie obejmuje pobierania danych ani drukowania wyniku.
 *
 * @par Złożoność i zasoby
 * Całkowita praca wynosi O(N), a dodatkowa pamięć kontenerów O(T).
 * System rezerwuje również zasoby i stosy wątków. W zwykłej ścieżce
 * wszystkie wątki są dołączane, a wektory automatycznie zwalniają pamięć.
 *
 * @retval 0 Obliczenia zakończyły się poprawnie.
 * @retval 1 Nie udało się odczytać danych albo N lub T jest poza zakresem.
 *
 * @note Wypisanie 50 miejsc po przecinku nie zapewnia 50 poprawnych miejsc.
 * Dokładność long double zależy od implementacji, a stała odniesienia
 * także jest zaokrąglana do tego typu. Inne grupowanie dodawań przy zmianie
 * liczby wątków może zmienić ostatnie cyfry wyniku.
 * @warning Operator wejścia nie sprawdza całej linii: np. T wpisane jako
 * 2.5 może zostać odczytane jako 2. Wyjątki związane z tworzeniem wątków
 * nie są obsługiwane; taki błąd może zakończyć program.
 */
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