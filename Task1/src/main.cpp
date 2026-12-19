#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <omp.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "trapezoid.h"

namespace {

const double kA = 0.0;
const double kB = 1.0;

const int kMinThreads = 1;
const int kMaxThreads = 8;
const int kRuns = 7;

long long readSteps(int argc, char** argv) {
    if (argc > 1) {
        if (argv[1][0] == 'h' && argv[1][1] == '=') {
            const double h = std::atof(argv[1] + 2);
            if (h > 0.0) {
                return static_cast<long long>(std::ceil((kB - kA) / h));
            }
            std::printf("Шаг должен быть положительным. Взято значение по умолчанию.\n");
        } else {
            const long long n = std::atoll(argv[1]);
            if (n > 0) {
                return n;
            }
            std::printf("Число шагов должно быть положительным. Взято значение по умолчанию.\n");
        }
    }
    return 10000000;
}

struct Result {
    double value;
    double seconds;
};

// берём лучшее время из kRuns запусков; threads == 0 - последовательная версия
Result bestOf(long long steps, int threads) {
    Result best = {0.0, 0.0};
    for (int i = 0; i < kRuns; ++i) {
        const double start = omp_get_wtime();
        const double value = (threads == 0) ? trapezoidSequential(kA, kB, steps)
                                            : trapezoidOpenMP(kA, kB, steps, threads);
        const double seconds = omp_get_wtime() - start;
        if (i == 0 || seconds < best.seconds) {
            best.value = value;
            best.seconds = seconds;
        }
    }
    return best;
}

double speedup(double base, double current) {
    return current > 0.0 ? base / current : 0.0;
}

}  // namespace

int main(int argc, char** argv) {
    SetConsoleOutputCP(CP_UTF8);

    const long long steps = readSteps(argc, argv);
    const double h = (kB - kA) / static_cast<double>(steps);
    const double exact = exactIntegral(kA, kB);

    std::printf("Метод трапеций (OpenMP) для f(x) = exp(-x^2) на отрезке [%g; %g]\n", kA, kB);
    std::printf("Шагов: %lld, шаг h = %.12g\n", steps, h);
    std::printf("Версия OpenMP: %d, логических процессоров: %d\n\n", _OPENMP, omp_get_num_procs());
    std::printf("Замеров на точку: %d, в таблице показано лучшее (минимальное) время.\n", kRuns);
    std::printf("Ускорение = время в 1 поток / время в N потоков (идеал для N потоков: N).\n\n");

    // прогрев, чтобы создать пул потоков заранее
    trapezoidSequential(kA, kB, steps);
    trapezoidOpenMP(kA, kB, steps, kMaxThreads);

    const Result seq = bestOf(steps, 0);
    std::printf("Последовательная программа (без OpenMP): %.15f, время %.6f с\n\n",
                seq.value, seq.seconds);

    std::printf("=== OpenMP (#pragma omp parallel for num_threads reduction) ===\n");
    std::printf("потоков |    значение интеграла |     время, с | ускорение\n");
    std::printf("--------+-----------------------+--------------+-----------\n");

    double base = 0.0;
    double maxDiff = 0.0;
    for (int threads = kMinThreads; threads <= kMaxThreads; ++threads) {
        const Result r = bestOf(steps, threads);
        if (threads == kMinThreads) {
            base = r.seconds;
        }
        if (std::fabs(r.value - seq.value) > maxDiff) {
            maxDiff = std::fabs(r.value - seq.value);
        }
        std::printf("%7d | %21.15f | %12.6f | %9.2f\n", threads, r.value, r.seconds,
                    speedup(base, r.seconds));
    }

    std::printf("\n");
    std::printf("Эталонное значение интеграла: %.15f\n", exact);
    std::printf("Погрешность метода на %lld шагах: %.3e %%\n", steps,
                std::fabs(seq.value - exact) / exact * 100.0);
    std::printf("Максимальное расхождение значения между числом потоков: %.3e\n", maxDiff);

    return 0;
}
