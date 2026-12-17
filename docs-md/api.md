# Справочник по API

Документ описывает публичные классы и методы библиотеки. Общую картину см. в [architecture.md](architecture.md), правила записи значений — в [meters.md](meters.md), параметры — в [configuration.md](configuration.md).

Все типы находятся в пространстве имён `wrtstat`.

## Базовые типы

```cpp
typedef std::size_t size_type;   // счётчики
typedef std::time_t time_type;   // метки времени
typedef std::time_t value_type;  // значения измерений (знаковое целое)
typedef std::size_t id_t;        // идентификатор агрегатора
constexpr id_t bad_id = static_cast<id_t>(-1);
```

Значения измерений целые. Если нужна дробная точность, умножьте значение на масштаб (например, секунды в миллисекунды).

`resolutions` задаёт единицу времени: `none`, `seconds`, `milliseconds`, `microseconds`, `nanoseconds`. Подробнее: [configuration.md](configuration.md#resolution).

## Структуры данных

Результат агрегации строится слоями. Каждая структура расширяет предыдущую.

```mermaid
classDiagram
  class reduced_info {
    time_type ts
    size_type count
    size_type lossy
    value_type min
    value_type max
    value_type avg
  }
  class reduced_data {
    data_type data
  }
  class aggregated_perc {
    value_type perc50
    value_type perc80
    value_type perc95
    value_type perc99
    value_type perc100
  }
  class aggregated_data
  reduced_info <|-- reduced_data
  reduced_data <|-- aggregated_data
  aggregated_perc <|-- aggregated_data
```

| Поле | Смысл |
|------|-------|
| `ts` | Метка начала окна (выровнена по `aggregation_step_ts`, см. [algorithm.md](algorithm.md#временные-окна)) |
| `count` | Сколько событий представляет окно, включая не попавшие в выборку |
| `lossy` | Сколько событий не попало в выборку индивидуально |
| `min`, `max` | Минимум и максимум по **всем** значениям. При `lossy > 0` `max` может не совпадать с `perc100` |
| `avg` | Среднее по всем значениям с учётом `count` |
| `data` | Выборка значений окна (после урезания на выходе не больше `outgoing_reduced_size`) |
| `perc50` ... `perc100` | Перцентили, рассчитанные по выборке `data` |

`aggregated_data::ptr` — это `std::unique_ptr<aggregated_data>`, а `aggregated_data::handler` — `std::function<void(ptr)>`.

Структура `aggregated_info` — то же, что `aggregated_data` без выборки `data`; поддерживает приближённое объединение (`operator+=`). См. [algorithm.md](algorithm.md#объединение-уже-агрегированных-данных).

## Фасад `wrtstat`

Заголовок: `<wrtstat/wrtstat.hpp>`. Основной класс для измерений в процессе.

### Создание

```cpp
wrtstat::wrtstat_options opt;           // = wrtstat::wrtstat::options_type
opt.resolution = wrtstat::resolutions::microseconds;
opt.aggregation_step_ts = 1000000;      // окно 1 секунда
opt.handler = [](const std::string& name, wrtstat::aggregated_data::ptr ag) { /* ... */ };
wrtstat::wrtstat stat(opt);
```

`wrtstat_options` — это [`registry_options`](configuration.md#таблица-параметров) плюс поле `handler`.

### Агрегаторы

| Метод | Что делает |
|-------|------------|
| `id_t create_aggregator(name, now)` | Создаёт агрегатор или возвращает `id` существующего. Для пустого имени возвращает `bad_id`. `now` задаёт начало первого окна; `0` означает «текущее время» |
| `std::string get_name(id)` | Имя по `id` (пустая строка, если не найден) |
| `bool del(name)` | Удаляет агрегатор. **Накопленные и не забранные окна пропадают без доставки.** `id` освобождается и может быть выдан повторно |
| `size_t aggregators_count()` | Размер внутреннего массива агрегаторов, а не число живых: в него входят нулевая позиция и позиции, освобождённые после `del` (для трёх агрегаторов вернёт 4) |
| `void enable(bool)`, `bool enabled()` | Включить или выключить сбор. См. [ниже](#отключение-сбора) |
| `set_initializer(fun)` | Функция, которая задаёт начальное состояние нового агрегатора. См. [ниже](#инициализатор) |

### Метры

Фабрики описаны в [meters.md](meters.md): `create_time_meter<D>`, `create_value_meter`, `create_size_meter`, `create_composite_meter<D>` и варианты `create_*_multi_meter`.

### Запись значений напрямую

| Метод | Что делает |
|-------|------------|
| `bool add(id, now, value, count)` | Добавляет значение в агрегатор по `id`. Возвращает `false`, если агрегатора нет или метка `now` старше текущего окна |
| `bool add(name, const reduced_data&)` | Добавляет готовое окно (слияние в reducer). Агрегатор создаётся по имени, если его нет |

`add` **не вызывает обработчик**. Закрывшиеся окна накапливаются в очереди агрегатора и забираются через [`pop`/`pushout`](#забор-результатов).

### Время

| Метод | Что делает |
|-------|------------|
| `time_type now()` | Текущее время в единицах `resolution` фасада (по `system_clock`) |
| `time_type now(resolutions)` / `now(time_type)` | То же в явно заданных единицах |
| `static now_t<D>()` | Текущее время в единицах `std::chrono::duration` `D` |

### Забор результатов

| Метод | Что возвращает | Что делает с очередью |
|-------|----------------|-----------------------|
| `pop(id)` | Одно готовое окно (самое старое) или `nullptr` | Берёт из очереди закрытых окон. Новые окна по времени **не закрывает** |
| `force_pop(id)` | Окно, которое сейчас накапливается, либо `nullptr` | Не смотрит в очередь закрытых окон |
| `pop_all(&list)` | Список пар `(имя, окно)`: по одному окну на агрегатор | Сначала закрывает окна, время которых вышло, затем берёт по одному окну |
| `force_pop_all(&list)` | Список пар `(имя, окно)`: по одному на агрегатор | Закрывает окна, время которых вышло, затем отдаёт закрытое окно из очереди, а если очередь пуста, накапливаемое |
| `pushout()` | Число доставленных окон | `pop_all` и передача каждого окна в `handler` |
| `force_pushout()` | Число доставленных окон | `force_pop_all` и передача в `handler` |

Правила доставки:

- Один вызов `pop`/`pushout` отдаёт **не более одного окна на агрегатор**. Чтобы опустошить очередь, вызывайте в цикле: `while (stat.pushout() != 0) {}`.
- Если `handler` не задан, `pushout()` забирает окна и **отбрасывает** их. Для ручного забора используйте `pop`/`pop_all`.
- Окна, закрытые точками метров (через `push`), передаются в `handler` сразу при закрытии, в потоке, который отправил точку. Подробнее: [concurrency.md](concurrency.md#обработчик-handler).
- Деструктор `wrtstat` вызывает `force_pushout()` в цикле, пока тот отдаёт окна, поэтому последние окна не теряются. Подробности: [limitations.md](limitations.md#force_pushout-и-деструктор).

### Обработчик (`handler`)

```cpp
opt.handler = [](const std::string& name, wrtstat::aggregated_data::ptr ag) {
  // name — имя агрегатора, ag — владеет окном
};
```

Обработчик вызывается без удержания внутренних блокировок, поэтому может обращаться к тому же `wrtstat`. Но он вызывается из потоков приложения, поэтому должен быть быстрым и потокобезопасным.

### Отключение сбора

При `enable(false)`:

- `add()` и `push()` возвращают `true`, но данные **не сохраняются**;
- `pop()`, `force_pop()` и `separate()` работают как обычно;
- агрегаторы, созданные при выключенном сборе, тоже получают признак «выключен»;
- проверка: `enabled()`.

### Инициализатор

```cpp
stat.set_initializer([](const std::string& name, wrtstat::reduced_data* rd) -> bool {
  // заполнить rd (например, восстановить состояние из хранилища)
  return true;   // true: rd будет добавлено в новый агрегатор
});
```

Вызывается при создании каждого нового агрегатора (если сбор включён). Задать его можно и через `registry_options::initializer`.

## Реестр `aggregator_registry`

Заголовок: `<wrtstat/aggregator/aggregator_registry.hpp>`. Используется внутри `wrtstat`; пригоден отдельно, когда не нужны метры и `handler` фасада.

| Метод | Что делает |
|-------|------------|
| `create_aggregator(name, now)`, `get_aggregator(id)`, `get_aggregator(name, now)` | Создание и поиск; возвращают `std::shared_ptr<aggregator_mt>` |
| `add`, `pop`, `force_pop`, `pop_all`, `force_pop_all` | Как в фасаде |
| `create_simple_pusher`, `create_data_pusher`, `create_reduced_pusher` | Функции-отправители для разных форм входных данных (см. ниже) |
| `create_composite_pusher` | Функция-отправитель для трёх агрегаторов сразу (время, чтение, запись) |
| `get_name`, `del`, `enable`, `enabled`, `set_initializer` | Как в фасаде |

Типы pusher'ов:

| Тип | Сигнатура | Для чего |
|-----|-----------|----------|
| `simple_pusher_t` | `(time_type now, time_type value, size_type count)` | Одно значение |
| `data_pusher_t` | `(time_type now, data_type&& values, size_type count)` | Пачка значений |
| `reduced_pusher_t` | `(const reduced_data&)` | Готовое окно |

Pusher держит слабую ссылку на агрегатор: после `del` или `clear` вызов безопасен и ничего не делает.

## Низкоуровневый API

Для использования без реестра, метров и блокировок.

| Класс | Заголовок | Потокобезопасность | Назначение |
|-------|-----------|--------------------|------------|
| `reducer` | `aggregator/reducer.hpp` | нет | Накопление значений одного окна |
| `separator` | `aggregator/separator.hpp` | нет | Разбиение потока на окна поверх `reducer` |
| `basic_aggregator` | `aggregator/basic_aggregator.hpp` | нет | Окна, перцентили, урезание, очередь готовых окон |
| `aggregator` | `aggregator/aggregator.hpp` | нет | `basic_aggregator` + создание pusher'ов |
| `aggregator_mt` | `aggregator/aggregator_mt.hpp` | да, один `mutex` | То же с блокировкой |

Основные методы `basic_aggregator`:

| Метод | Что делает |
|-------|------------|
| `add(ts, value, count)`, `add(ts, data, count)`, `add(reduced_data)` | Записывают значение, пачку или готовое окно. Без обработчика |
| `push(..., handler)` | То же, но закрывшиеся окна передаются в `handler` |
| `separate(force)` | Закрывает окна, время которых вышло (по текущему времени); результат кладёт в очередь |
| `separate(ts_now, handler, force)` | То же с явным временем и обработчиком |
| `pop()` | Самое старое готовое окно из очереди |
| `force_pop()` | Накапливаемое окно (завершает его досрочно) |
| `aggregate_current()` | Снимок накапливаемого окна **без закрытия**; данные продолжают копиться |
| `enable(bool)`, `enabled()` | Отключение сбора |
| `clear(ts_now)` | Сбрасывает состояние. Pusher'ы, созданные до `clear`, перестают работать |
| `size()`, `size(&data_size, &capacity)` | Число окон и объём памяти (для диагностики) |

Метод `add` возвращает `false`, если метка времени старше текущего окна: такие значения отбрасываются намеренно. См. [algorithm.md](algorithm.md#устаревшие-значения).

Минимальный пример без фасада:

```cpp
#include <wrtstat/aggregator/aggregator.hpp>

wrtstat::aggregator_options opt;
opt.aggregation_step_ts = 10;
opt.resolution = wrtstat::resolutions::seconds;

wrtstat::basic_aggregator ag(100, opt);       // начало окон: ts = 100
ag.add(100, 5, 1);
ag.add(105, 7, 1);
ag.add(110, 9, 1);                            // закрывает окно [100, 110)

if (auto w = ag.pop()) {
  // w->ts == 100, w->count == 2, w->min == 5, w->max == 7, w->avg == 6
}
```

## Мульти-агрегатор и пакер

Классы `multi_aggregator` и `basic_packer` описаны отдельно: [multi-aggregator.md](multi-aggregator.md) и [packer.md](packer.md).

## Запросы и ответы (`wrtstat/api`)

Структуры для передачи окон между процессами.

| Структура | Поля | Назначение |
|-----------|------|------------|
| `request::push` | `name` + все поля `aggregated_data` | Одно окно одной метрики |
| `response::push` | `status` | Ответ на `push` |
| `request::multi_push` | `sep`, `legend`, `data` (список `push`) | Пакет окон; `sep` разделяет имена, `legend` — словарь для сжатия имён |
| `response::multi_push` | `status`, `error` | Ответ на `multi_push` |
| `request::del` | `names` | Удаление метрик |
| `response::del` | нет полей | Ответ на `del` |

Для каждой структуры есть JSON-описание в `*_json.hpp` (обычный формат) и `*_json_compact.hpp` (компактный формат, массивы вместо объектов). Примеры вывода: [packer.md](packer.md#формат-json).

## Загрузка и сохранение опций

```cpp
#include <wrtstat/options/load_options.hpp>

std::string err;
wrtstat::wrtstat_options opt;
if (!wrtstat::load_options("config.json", &opt, &err))   // файл или строка с JSON-объектом
  std::cerr << err << "\n";

std::string json = wrtstat::serialize_options(opt);
```

Подробнее: [configuration.md](configuration.md#загрузка-из-json).
