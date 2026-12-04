# Архитектура

Документ описывает состав библиотеки, связи между компонентами и модель владения объектами. Алгоритм обработки значений вынесен в [algorithm.md](algorithm.md).

## Два режима использования

Библиотека поддерживает два независимых сценария:

```mermaid
flowchart LR
  subgraph local ["Режим 1: измерения внутри процесса"]
    M["метры (RAII-точки)"] --> W["wrtstat (фасад)"]
    W --> RG["aggregator_registry"]
    RG --> AG["агрегаторы по id"]
  end
  subgraph transport ["Режим 2: приём и пересылка готовых окон"]
    IN["push / multi_push (JSON)"] --> MA["multi_aggregator"]
    MA --> PK["basic_packer"]
    PK --> OUT["multi_push (JSON)"]
  end
  AG --> H["handler / pop / pushout"]
```

| Режим | Когда использовать | Главный класс |
|-------|--------------------|---------------|
| 1. Измерения в процессе | Вы мерите латентность, размеры, значения в своём приложении | `wrtstat` |
| 2. Агрегация чужих окон | Вы принимаете окна от многих источников, сводите и пересылаете дальше | `multi_aggregator`, `basic_packer` |

Режимы можно сочетать: окна, полученные из `wrtstat` через `handler`, можно отправить в пакер и передать дальше.

## Слои режима 1

```mermaid
flowchart TB
  subgraph app ["Код приложения"]
    U["create / create_shared / add"]
  end
  subgraph meters ["wrtstat/meters"]
    TM["time_meter"]
    VM["value_meter"]
    SM["size_meter"]
    CM["composite_meter"]
    MM["multi_meter"]
  end
  subgraph facade ["Фасад"]
    WS["wrtstat"]
  end
  subgraph registry ["Реестр"]
    RGS["aggregator_registry"]
    DC["dict: имя в id"]
    PL["pool: буферы"]
  end
  subgraph agg ["Агрегатор"]
    MT["aggregator_mt: mutex"]
    BA["basic_aggregator"]
    SP["separator: окна"]
    RD["reducer: накопление"]
  end
  U --> meters
  meters -->|"pusher: std::function"| RGS
  U --> WS
  WS --> RGS
  RGS --> DC
  RGS --> PL
  RGS --> MT
  MT --> BA
  BA --> SP
  SP --> RD
```

Роль каждого слоя:

| Слой | Класс | Что делает |
|------|-------|------------|
| Метры | `time_meter`, `value_meter`, `size_meter`, `composite_meter`, `multi_meter` | Фабрики RAII-точек; точка отправляет измерение при уничтожении. См. [meters.md](meters.md) |
| Фасад | `wrtstat` | Единая точка входа: создаёт агрегаторы и метры, хранит `handler`, выполняет `pushout`/`pop` |
| Реестр | `aggregator_registry` | Хранит агрегаторы по `id`, сопоставляет имена и `id`, выдаёт буферы из пула |
| Потокобезопасная обёртка | `aggregator_mt` | Один `mutex` на агрегатор, вызов обработчиков вне блокировки |
| Ядро агрегатора | `basic_aggregator` | Принимает значения, считает перцентили, урезает результат, хранит очередь готовых окон |
| Окна | `separator` | Выравнивает время, закрывает окна, хранит очередь закрытых |
| Накопление | `reducer` | Накапливает значения окна в уровнях, считает `min`, `max`, `avg`, `count`, `lossy` |

Для однопоточного использования без реестра доступны `aggregator` (без блокировок) и `basic_aggregator`. Они описаны в [api.md](api.md#низкоуровневый-api).

## Слои режима 2

```mermaid
flowchart LR
  J["JSON: push или multi_push"] --> D["разбор (wjson)"]
  D --> MAG["multi_aggregator"]
  subgraph shards ["шарды: hash(имя) % hash_size"]
    S1["шард 1: mutex + basic_multi_aggregator"]
    S2["шард 2: mutex + basic_multi_aggregator"]
    SN["шард N: mutex + basic_multi_aggregator"]
  end
  MAG --> shards
  shards -->|"push_handler: request::push"| PK["basic_packer"]
  PK -->|"multi_pop / pushout"| MP["multi_push: пакет ограниченного размера"]
  MP --> S["сериализация в JSON"]
```

Подробнее: [multi-aggregator.md](multi-aggregator.md) и [packer.md](packer.md).

## Структура каталогов

| Каталог | Содержимое |
|---------|------------|
| `wrtstat/wrtstat.hpp`, `wrtstat.cpp` | Фасад `wrtstat` |
| `wrtstat/meters/` | RAII-метры и их точки (только заголовки) |
| `wrtstat/aggregator/` | `reducer`, `separator`, `basic_aggregator`, `aggregator`, `aggregator_mt`, `aggregator_registry` |
| `wrtstat/aggregator/api/` | Структуры данных `reduced_info`, `reduced_data`, `aggregated_perc`, `aggregated_data` |
| `wrtstat/aggregator/api/json/` | JSON-сериализаторы этих структур (обычный и компактный формат) |
| `wrtstat/aggregator/options/` | Опции `reducer_options`, `separator_options`, `aggregator_options`, `registry_options` и их JSON |
| `wrtstat/multi_aggregator/` | `basic_multi_aggregator`, `multi_aggregator` и их опции |
| `wrtstat/multi_packer/` | `basic_packer` и `packer_options` |
| `wrtstat/api/` | Запросы и ответы `push`, `multi_push`, `del` и их JSON |
| `wrtstat/options/` | `load_options`, `serialize_options` |
| `wrtstat/system/` | `dict`, `pool`, `allocator`, `rwlock`, `empty_mutex`, `spinlock` |

## Владение и время жизни

```mermaid
flowchart TB
  W["wrtstat"] -->|"unique_ptr"| R["aggregator_registry"]
  R -->|"shared_ptr"| A["aggregator_mt"]
  R --> D["dict: имя и id"]
  R --> P["pool: буферы"]
  P -.->|"allocator ссылается на пул"| A
  M["point / meter: pusher"] -.->|"weak_ptr"| A
```

Правила, которые из этого следуют:

- **Точки и метры не продлевают жизнь агрегатора.** Pusher внутри метра держит `weak_ptr` на агрегатор. Если агрегатор удалён (`del`), а метр или точка ещё живы, их `push` просто ничего не делает, без обращения к освобождённой памяти.
- **`clear()` отключает старые pusher'ы.** При очистке агрегатор получает новый внутренний токен, и pusher'ы, созданные до очистки, больше не пишут в него. Новые pusher'ы работают.
- **Пул объявлен раньше агрегаторов.** Аллокаторы агрегаторов ссылаются на пул, поэтому порядок членов в `aggregator_registry` и `basic_multi_aggregator` важен: агрегаторы уничтожаются до пула.
- **Идентификаторы.** `dict` выдаёт числовые `id` для имён. Освобождённые `id` (после `del`) используются повторно. Подробности: [concurrency.md](concurrency.md#идентификаторы-и-словарь-имён).

## Данные, которые движутся по системе

```mermaid
flowchart LR
  S["sample: ts, value, count"] --> RI["reduced_info: ts, count, lossy, min, max, avg"]
  RI --> RD["reduced_data: reduced_info + data"]
  RD --> AD["aggregated_data: reduced_data + perc50 ... perc100"]
  AD --> RP["request::push: aggregated_data + name"]
  RP --> MP["request::multi_push: sep, legend, список push"]
```

Структуры описаны в [api.md](api.md#структуры-данных), форматы JSON — в [packer.md](packer.md#формат-json).
