#include "trapezoid.h"

#include <cmath>

double f(double x) {
    return std::exp(-x * x);
}

double exactIntegral(double a, double b) {
    // первообразная через erf
    return std::sqrt(std::acos(-1.0)) / 2.0 * (std::erf(b) - std::erf(a));
}

// в цикле только внутренние узлы, концы добавляем отдельно с весом 1/2
double trapezoidSequential(double a, double b, long long steps) {
    const double h = (b - a) / static_cast<double>(steps);

    double sum = 0.0;
    for (long long k = 1; k < steps; ++k) {
        sum += f(a + static_cast<double>(k) * h);
    }

    return h * (0.5 * f(a) + sum + 0.5 * f(b));
}

// отличие от последовательной версии - одна директива;
// reduction даёт каждому потоку свою sum, в конце они складываются
double trapezoidOpenMP(double a, double b, long long steps, int threads) {
    const double h = (b - a) / static_cast<double>(steps);

    double sum = 0.0;
#pragma omp parallel for num_threads(threads) reduction(+ : sum)
    for (long long k = 1; k < steps; ++k) {
        sum += f(a + static_cast<double>(k) * h);
    }

    return h * (0.5 * f(a) + sum + 0.5 * f(b));
}
