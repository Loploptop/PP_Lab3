#pragma once

// f(x) = exp(-x^2)
double f(double x);

// точное значение для проверки
double exactIntegral(double a, double b);

// последовательная версия
double trapezoidSequential(double a, double b, long long steps);

// то же самое, но с parallel for
double trapezoidOpenMP(double a, double b, long long steps, int threads);
