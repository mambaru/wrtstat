# Сборка, тесты и интеграция

## Требования

| Что | Для чего |
|-----|----------|
| Компилятор с поддержкой C++20 (по умолчанию GCC или Clang) | Сборка. Стандарт задаётся переменной `CXX_STANDARD`, по умолчанию 20 |
| CMake 3.10 или новее | Сборка |
| Подмодули `faslib`, `wjson`, `cmake-ci` (каталог `external/`) | Зависимости и система сборки; подтягиваются при `make init` |
| `lcov` и `genhtml` | Отчёт о покрытии (`make coverage`, `make coverage-report`) |
| `doxygen` | `make doc` |
| `cppcheck` | `make cppcheck` |
| `valgrind` | Проверка памяти в части тестов и примеров |
| Docker | Цели `docker-*` |

Подмодули не нужно менять: библиотека использует их как есть.

## Быстрый старт

```bash
git clone --recurse-submodules https://github.com/mambaru/wrtstat.git
cd wrtstat
make tests        # сборка и запуск тестов
make release      # обычная сборка библиотеки
```

Если репозиторий склонирован без подмодулей, `make` сам загрузит `external/cmake-ci`.

## Цели Makefile

Полный список: `make help`.

| Цель | Что делает |
|------|------------|
| `make release` | Основная сборка. Цель по умолчанию |
| `make init` | Только конфигурация CMake (`cmake -B ./build`) |
| `make static` | Статическая библиотека (`BUILD_SHARED_LIBS=OFF`) |
| `make shared` | Динамическая библиотека (`BUILD_SHARED_LIBS=ON`) |
| `make tests` | Сборка с тестами и запуск `ctest --output-on-failure` |
| `make paranoid` | Сборка с тестами и строгими предупреждениями (`PARANOID_WARNINGS=ON`); предупреждения считаются ошибками |
| `make paranoid-tests` | То же, что `paranoid`, плюс запуск тестов |
| `make debug` | `Debug` и дополнительные предупреждения (`EXTRA_WARNINGS=ON`) |
| `make coverage` | Сборка с покрытием, запуск тестов, краткая сводка |
| `make coverage-report` | То же плюс HTML-отчёт в `docs/html/cov-report/index.html` |
| `make cppcheck` | Статический анализ |
| `make doc` | Doxygen, результат в `docs/html` |
| `make install` | Установка из `./build`: `make install ARGS="--prefix ./out"` |
| `make clean` | Очистка `build/` и сгенерированной документации |
| `make update`, `make upgrade` | Обновление подмодуля `cmake-ci` и скриптов |
| `make docker-build`, `docker-run`, `docker-rm` | Образ для сборки в Docker |

Примеры:

```bash
make shared VERBOSE=1 ARGS=-j8        # динамическая библиотека, 8 потоков
BUILD_SHARED_LIBS=ON make tests       # тесты на динамической библиотеке
make install ARGS="--prefix ./build/test-install"
```

## Опции CMake

Опции можно задать через `-D` или переменные окружения.

| Опция | По умолчанию | Назначение |
|-------|--------------|------------|
| `BUILD_TESTING` | `OFF` | Собрать тесты (и примеры с тестами, если включено `WITH_SAMPLES`) |
| `WITH_SAMPLES` | `ON` | Собрать `examples/` и `benchmarks/` вместе с тестами |
| `BUILD_SHARED_LIBS` | `OFF` | Динамическая библиотека вместо статической |
| `CODE_COVERAGE` | `OFF` | Инструментирование для покрытия (GCC: `-fprofile-update=atomic`, чтобы многопоточные тесты не теряли счётчики) |
| `EXTRA_WARNINGS` | `OFF` | Дополнительные предупреждения |
| `PARANOID_WARNINGS` | `OFF` | Строгие предупреждения; включает `EXTRA_WARNINGS` |
| `NO_MEMCHECK` | `OFF` | Отключить запуск тестов под valgrind |
| `WCI_FETCH_LIBS` | `ON` | Скачивать недостающие сторонние библиотеки |

## Тесты

Все наборы собираются в один исполняемый файл `test_wrtstat`.

| Файл | Что проверяет |
|------|---------------|
| `tests/reducer_suite.cpp` | Накопление значений, уровни, режимы сжатия, `lossy`, пустые и граничные размеры |
| `tests/separator_suite.cpp` | Разбиение на окна, выравнивание времени, устаревшие метки |
| `tests/aggregator_suite.cpp` | Перцентили, снимок текущего окна, урезание на выходе, варианты `push`, слияние `reduced_info` и `aggregated_info` |
| `tests/wrtstat_suite.cpp` | Фасад: метры (время, значение, размер, составной, мульти-метры), `del`, `pop_all`, `enable`, `pushout`, работа без обработчика |
| `tests/multi_aggregator_suite.cpp` | Мульти-агрегатор: `push`, `del`, `pushout`, `size` |
| `tests/packer_suite.cpp` | Пакер: очередь по размеру, сжатие и восстановление имён |
| `tests/json_suite.cpp` | JSON-сериализация структур |
| `tests/options_suite.cpp` | Загрузка опций (строка, файл), ошибки, круговая сериализация |
| `tests/regression_suite.cpp` | Регрессии найденных ошибок: нулевой шаг, скачок времени, `perc100`, pusher после `clear`, повторный вход из обработчика, пул, многопоточный стресс-тест реестра |

Запуск вручную:

```bash
cd build
ctest --output-on-failure
```

`tests/memcheck.sh` запускает произвольную команду под `valgrind --tool=memcheck --leak-check=full` и возвращает ошибку при утечках.

## Покрытие кода

```bash
make coverage          # краткая сводка в терминале
make coverage-report   # HTML-отчёт: docs/html/cov-report/index.html
```

Скрипт `scripts/coverage-report.sh` строит отчёт через `lcov` и `genhtml`. Он отличается от скрипта в подмодуле `cmake-ci` тем, что запускает их с `--ignore-errors inconsistent`: lcov 2.x с GCC 14 сообщает `mismatched end line` для функций из макроса `UNIT`, при этом счётчики строк корректны. Подмодуль не изменяется.

Открыть отчёт из Windows при работе в WSL можно через сетевой путь WSL (`\\wsl.localhost\<имя дистрибутива>\...\docs\html\cov-report\index.html`) либо командой `explorer.exe docs/html/cov-report/index.html` из каталога проекта.

Опубликованные отчёты: [Doxygen](https://mambaru.github.io/wrtstat/index.html), [покрытие](https://mambaru.github.io/wrtstat/cov-report/index.html).

## Примеры и бенчмарки

Примеры собираются вместе с тестами (`make tests`, опция `WITH_SAMPLES`), исполняемые файлы лежат в каталоге сборки.

| Пример | Что показывает |
|--------|----------------|
| `example1.cpp` | `value_meter` с `resolution = none`, получение окна через `force_pop` |
| `example2.cpp` | Наглядная раскладка значений по позициям (принцип выбора позиций в reducer), подключает `reducer` и `separator` |
| `example3.cpp` | Агрегатор без блокировок с пулом буферов и разными настройками reducer |
| `example4.cpp` | `time_meter`: точка внутри `std::function`, измерение с ожиданием |
| `example5.cpp` | `size_meter` |
| `example6.cpp` | Запись готовых окон по именам через `wrtstat::add` (нагрузочный тест) |
| `example7.cpp` | `basic_multi_aggregator` с обработчиком |
| `example8.cpp` | `multi_aggregator` и цепочка обработчиков (нагрузочный тест) |
| `example9.cpp` | `handler` фасада и `pushout` |
| `example_j.cpp` | Генерация и загрузка JSON-конфигурации (`serialize_options`, `load_options`) |

Бенчмарки (`benchmarks/`): `bm_reduce`, `bm_aggregator`, `bm_reservoir`, `bm_hashmap`.

## Подключение к своему проекту

Как подкаталог (подмодуль):

```cmake
add_subdirectory(external/wrtstat)
target_link_libraries(my_app PRIVATE wrtstat)
```

После установки (`make install`):

```cmake
find_package(wrtstat REQUIRED)
target_link_libraries(my_app PRIVATE wrtstat)
```

Библиотека зависит от `faslib` и `wjson`: они подключаются автоматически через `target_link_libraries`. Заголовки находятся в `wrtstat/`, главный из них — `<wrtstat/wrtstat.hpp>`.

Минимальная программа:

```cpp
#include <wrtstat/wrtstat.hpp>
#include <iostream>

int main()
{
  wrtstat::wrtstat_options opt;
  opt.resolution = wrtstat::resolutions::milliseconds;
  opt.aggregation_step_ts = 1000;                        // окно 1 секунда
  opt.handler = [](const std::string& name, wrtstat::aggregated_data::ptr ag) {
    std::cout << name << " count=" << ag->count << " p50=" << ag->perc50 << "\n";
  };

  wrtstat::wrtstat stat(opt);
  auto id = stat.create_aggregator("latency", 0);
  auto meter = stat.create_time_meter<std::chrono::milliseconds>(id);

  { auto point = meter.create(1); /* измеряемая работа */ }

  while (stat.force_pushout() != 0) {}   // все окна, включая накапливающееся
}
```

Подробнее о выдаче окон при завершении работы: [limitations.md](limitations.md#force_pushout-и-деструктор).
