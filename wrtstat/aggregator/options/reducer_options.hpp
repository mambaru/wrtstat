#pragma once
#include <cstddef>
#include <wrtstat/aggregator/api/types.hpp>

namespace wrtstat {

struct reducer_options
{
  enum class mode{
    sorting = 1, 
    nth = 2,
    adapt = 3
  };
  size_type reducer_limit = 4096;
  size_type reducer_levels = 256;
  mode reducer_mode = mode::adapt;
  mode initial_mode = mode::adapt;
  // Резервуарная выборка при переполнении. Выключена: новые значения отбрасываются
  // и в выборке остаются первые значения окна. Включена: n-е значение окна
  // заменяет случайное сохраненное с вероятностью K/n (алгоритм R, K = limit*levels).
  // Детерминированна: одинаковый поток дает одинаковый результат.
  bool reservoir = false;
};

}
