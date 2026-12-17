
[![tag](https://img.shields.io/github/v/tag/mambaru/wrtstat.svg?sort=semver)](https://github.com/mambaru/wrtstat/tree/master)
[![Build Status](https://github.com/mambaru/wrtstat/workflows/C++%20CI/badge.svg?branch=master)](https://github.com/mambaru/wrtstat/tree/master)
[![Build Status](https://github.com/mambaru/wrtstat/workflows/C++%20CI/badge.svg?branch=mambaru)](https://github.com/mambaru/wrtstat/tree/mambaru)
[![Build Status](https://travis-ci.com/mambaru/wrtstat.svg?branch=master)](https://travis-ci.com/mambaru/wrtstat)
[![Build Status](https://travis-ci.com/mambaru/wrtstat.svg?branch=mambaru)](https://travis-ci.com/mambaru/wrtstat)
[![codecov](https://codecov.io/gh/mambaru/wrtstat/branch/master/graph/badge.svg)](https://codecov.io/gh/mambaru/wrtstat)

Библиотека общего назначения на C++ для сбора и агрегации числовых метрик (временные окна, lossy-сэмплирование, перцентили).

## Зачем нужен wrtstat

В промышленной эксплуатации сервисы одновременно ведут миллионы счетчиков: времена ответов, размеры сообщений, количество операций. Чтобы понимать, всё ли с ними в порядке, нужна короткая сводка: сколько было запросов, самый быстрый и самый медленный, среднее время и «типичное худшее» время, то есть за какое время укладываются 95% запросов. Сырые данные за такой поток не покажешь на экране и не отправишь целиком. wrtstat собирает эту сводку через заданные промежутки времени, например каждые 10 секунд, и тратит на неё заранее известный объём памяти.

Что он делает хорошо:

- **Точные количество, самое быстрое и самое медленное, среднее.** Они считаются по всем запросам, даже если часть подробностей пришлось отбросить.
- **Предсказуемая память.** Она задаётся настройками и не растёт вместе с нагрузкой.
- **Простое подключение.** Замер оформляется в коде в несколько строк, дальше библиотека всё делает сама. Скрытых фоновых потоков и таймеров внутри нет.
- **Не привязан к конкретному фреймворку.** Сводки можно сразу передавать в свою систему мониторинга или забирать по запросу.
- **Объединение данных с нескольких серверов.** Сводки от разных серверов можно собрать в одну и переслать дальше компактными пакетами.

Важно понимать границы применения. «Типичные» значения, такие как 95-й процент, приблизительные, поэтому wrtstat подходит для наблюдения за производительностью и поиска проблем, но не для расчётов, где нужна точность до последней цифры, например для биллинга или финансовой отчётности. Подробности для разработчиков собраны в [docs-md/limitations.md](docs-md/limitations.md).

## Документация и ссылки

* [Документация](docs-md/README.md):
  [основной алгоритм](docs-md/algorithm.md),
  [архитектура](docs-md/architecture.md),
  [метры](docs-md/meters.md),
  [справочник по API](docs-md/api.md),
  [конфигурация](docs-md/configuration.md),
  [мульти-агрегатор](docs-md/multi-aggregator.md),
  [пакер](docs-md/packer.md),
  [многопоточность](docs-md/concurrency.md),
  [ограничения](docs-md/limitations.md),
  [сборка](docs-md/build.md).
* [История изменений](CHANGELOG.md).
* Документация [doxygen](https://mambaru.github.io/wrtstat/index.html).
* Репозитарий на [github.com](https://github.com/mambaru/wrtstat).
* Отчет [coverage](https://mambaru.github.io/wrtstat/cov-report/index.html)
