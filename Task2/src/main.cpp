// рпк1 на OpenMP: узел = поток чтения/вычисления + поток записи
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <omp.h>

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <queue>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

struct Result {
    std::uint64_t number;
    bool prime;
    std::size_t node;
};

// очередь узла под замком OpenMP
struct NodeQueue {
    std::queue<Result> items;
    omp_lock_t lock;
    bool finished = false;  // читатель закончил
};

// каждое поле пишет только один поток, поэтому без синхронизации
struct Statistics {
    std::size_t read = 0;
    std::size_t written = 0;
};

bool isPrime(std::uint64_t n) {
    if (n < 2)
        return false;

    if (n == 2)
        return true;

    if (n % 2 == 0)
        return false;

    for (std::uint64_t d = 3; d <= n / d; d += 2) {
        if (n % d == 0)
            return false;
    }

    return true;
}

// пропускаем BOM, отрицательные и строки с мусором не принимаем
bool parseNumber(std::string line, std::uint64_t& value) {
    if (line.compare(0, 3, "\xEF\xBB\xBF") == 0)
        line.erase(0, 3);

    if (line.find('-') != std::string::npos)
        return false;

    std::istringstream parser(line);
    return (parser >> value) && !(parser >> std::ws && !parser.eof());
}

// задержка для моделирования скорости, как в ЛР2
void sleepMs(unsigned ms) {
    if (ms != 0)
        std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

void readerWorker(
    std::size_t node,
    std::ifstream& input,
    NodeQueue& queue,
    Statistics& stats,
    unsigned computeDelayMs)
{
    std::string line;

    while (true) {
        bool haveLine = false;

        // читаем файл по одному
#pragma omp critical(inputFile)
        {
            haveLine = static_cast<bool>(std::getline(input, line));
        }

        if (!haveLine)
            break;

        std::uint64_t value = 0;

        if (!parseNumber(line, value)) {
#pragma omp critical(console)
            {
                std::cerr << "Некорректная строка: " << line << '\n';
            }
            continue;
        }

        const bool prime = isPrime(value);

        sleepMs(computeDelayMs);

        omp_set_lock(&queue.lock);
        queue.items.push(Result{value, prime, node});
        omp_unset_lock(&queue.lock);

        ++stats.read;
    }

    // под тем же замком, чтобы писатель не вышел раньше времени
    omp_set_lock(&queue.lock);
    queue.finished = true;
    omp_unset_lock(&queue.lock);
}

void writerWorker(
    NodeQueue& queue,
    std::ofstream& output,
    Statistics& stats,
    unsigned writerDelayMs)
{
    while (true) {
        Result result{};
        bool haveResult = false;
        bool done = false;

        omp_set_lock(&queue.lock);

        if (!queue.items.empty()) {
            result = queue.items.front();
            queue.items.pop();
            haveResult = true;
        } else if (queue.finished) {
            done = true;
        }

        omp_unset_lock(&queue.lock);

        if (done)
            break;

        // пусто - проверяем снова (condition_variable в OpenMP нет)
        if (!haveResult)
            continue;

        sleepMs(writerDelayMs);

        bool ok = true;

        // пишем в файл по одному
#pragma omp critical(outputFile)
        {
            output << result.number << ';'
                   << (result.prime ? "да" : "нет")
                   << ';' << result.node << '\n';

            ok = static_cast<bool>(output);
        }

        if (!ok) {
#pragma omp critical(console)
            {
                std::cerr << "Ошибка записи файла\n";
            }
            break;
        }

        ++stats.written;
    }
}

int main(int argc, char* argv[]) {
    SetConsoleOutputCP(CP_UTF8);

    if (argc < 3 || argc > 6) {
        std::cerr
            << "Использование: " << argv[0]
            << " input.txt output.csv"
            << " [число_узлов=2]"
            << " [задержка_вычисления=0]"
            << " [задержка_записи=0]\n";

        return EXIT_FAILURE;
    }

    std::string inputPath = argv[1];
    std::string outputPath = argv[2];

    std::size_t nodes = 2;
    unsigned computeDelayMs = 0;
    unsigned writerDelayMs = 0;

    try {
        if (argc >= 4)
            nodes = std::stoul(argv[3]);
        if (argc >= 5)
            computeDelayMs = std::stoul(argv[4]);
        if (argc >= 6)
            writerDelayMs = std::stoul(argv[5]);
    } catch (const std::exception&) {
        std::cerr << "Параметры должны быть неотрицательными целыми числами\n";
        return EXIT_FAILURE;
    }

    if (nodes == 0 || nodes > 32) {
        std::cerr << "Число узлов должно быть от 1 до 32\n";
        return EXIT_FAILURE;
    }

    std::ifstream input(inputPath);

    if (!input) {
        std::cerr << "Не удалось открыть входной файл\n";
        return EXIT_FAILURE;
    }

    std::ofstream output(outputPath, std::ios::trunc);

    if (!output) {
        std::cerr << "Не удалось открыть выходной файл\n";
        return EXIT_FAILURE;
    }

    output << "Число;Простое;Узел\n";

    std::vector<NodeQueue> queues(nodes);
    std::vector<Statistics> stats(nodes);

    for (auto& q : queues)
        omp_init_lock(&q.lock);

    // нужно ровно 2N потоков
    omp_set_dynamic(0);

    const int threadsWanted = static_cast<int>(2 * nodes);
    int threadsStarted = 0;

    const double start = omp_get_wtime();

    // потоки 2i и 2i+1 - узел i
#pragma omp parallel num_threads(threadsWanted)
    {
#pragma omp single
        threadsStarted = omp_get_num_threads();

        if (threadsStarted == threadsWanted) {
            const int id = omp_get_thread_num();
            const std::size_t node = static_cast<std::size_t>(id / 2);

            if (id % 2 == 0)
                readerWorker(node, input, queues[node], stats[node], computeDelayMs);
            else
                writerWorker(queues[node], output, stats[node], writerDelayMs);
        }
    }

    const double finish = omp_get_wtime();

    for (auto& q : queues)
        omp_destroy_lock(&q.lock);

    if (threadsStarted != threadsWanted) {
        std::cerr << "Не удалось запустить " << threadsWanted << " потоков\n";
        return EXIT_FAILURE;
    }

    output.flush();

    std::size_t totalRead = 0;
    std::size_t totalWritten = 0;

    for (const auto& s : stats) {
        totalRead += s.read;
        totalWritten += s.written;
    }

    std::cout << "Количество узлов: "
              << nodes << " (потоков OpenMP: " << threadsStarted << ")\n";

    std::cout << "Обработано чисел: "
              << totalRead << '\n';

    std::cout << "Записано результатов: "
              << totalWritten << '\n';

    std::cout << "Время работы: "
              << finish - start
              << " с\n";

    std::cout << "Результаты сохранены в: "
              << outputPath << '\n';

    return (totalRead == totalWritten && output)
        ? EXIT_SUCCESS
        : EXIT_FAILURE;
}
