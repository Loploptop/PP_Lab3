# Lab3 — задания ЛР1 и ЛР2 средствами OpenMP

```
Lab3/
├── Lab3.sln                    решение Visual Studio (два проекта)
├── Task1/                      задание ЛР1: метод трапеций
│   ├── include/trapezoid.h
│   └── src/trapezoid.cpp       последовательная версия + та же с #pragma omp parallel for
│       src/main.cpp            замеры для 1…8 потоков
└── Task2/                      задание ЛР2: модель рпк1
    ├── src/main.cpp            omp parallel, omp critical, omp_lock_t
    └── data/input.txt          10 000 чисел (input_small.txt — первые 1 500)
```

## Сборка

Открыть `Lab3.sln`, конфигурация **Release | Win32** (как в ЛР1). OpenMP включён
в свойствах проектов (`/openmp`), MSVC поддерживает OpenMP 2.0.

## Запуск

```
build\Win32\Release\Task1.exe                 10 000 000 шагов
build\Win32\Release\Task1.exe 1000000         число шагов
build\Win32\Release\Task1.exe h=0.000001      величина шага

cd Task2\data
..\..\build\Win32\Release\Task2.exe input.txt output1.csv 3 1 10
..\..\build\Win32\Release\Task2.exe input.txt output2.csv 3 10 1
..\..\build\Win32\Release\Task2.exe input.txt output3.csv 3 5 5
```

Параметры Task2: входной файл, выходной файл, число узлов (1–32), задержка
вычисления в мс, задержка записи в мс. Каждый узел — два потока OpenMP.
