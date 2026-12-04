#include <fas/testing.hpp>
#include <wrtstat/aggregator/reducer.hpp>
#include <numeric>
#include <algorithm>
#include <cmath>
#include <random>


namespace {

template< int Limit, int Levels,  typename T>
void empty_reducer(T& t)
{
  using namespace fas::testing;
  using namespace wrtstat;
  reducer_options ro;
  ro.reducer_limit = Limit;
  ro.reducer_levels = Levels;
  reducer r(ro);
  r.add(1,1);
  // Заполнили все доступные массивы в первой итерации i3
  t << is_true<expect>( r.filled() ) << FAS_FL;
  // Суммарный размер массивов при полном заполнении = limit*levels
  t << equal<expect, size_t>( r.size(), 0 ) << FAS_FL;
  // Суммарный вызов add * 2 (передавали count == 2 )
  t << equal<expect, size_t>( r.total_count(), 1 ) << FAS_FL;
  // Расчетное количество выброшенных значений при прореживании (останется только массив длиной ro.limit)
  t << equal<expect, size_t>( r.lossy_count(), 1 ) << FAS_FL;
  // Минимальное значение
  t << equal<expect, size_t>( r.min(), 1 ) << FAS_FL;
  // Текущее максимальное значение
  t << equal<expect, size_t>( r.max(), 1 ) << FAS_FL;

  auto res = r.detach();
  t << is_true<assert>( res!=nullptr ) << FAS_FL;
  t << stop;
  t << equal<expect, size_t>( res->count, 1 ) << FAS_FL; 
  t << equal<expect, size_t>( res->lossy, 1 ) << FAS_FL;
  t << equal<expect, size_t>( res->lossy, 1 ) << FAS_FL;
  t << equal<expect, size_t>( res->min, 1) << FAS_FL;
  t << equal<expect, size_t>( res->max, 1) << FAS_FL;
  t << equal<expect, size_t>( res->avg, 1) << FAS_FL;
}
  
UNIT(empty_reducer_0_0, "")
{
  empty_reducer<0,0>(t);
}

UNIT(empty_reducer_0_1, "")
{
  empty_reducer<0,1>(t);
}

UNIT(empty_reducer_1_0, "")
{
  empty_reducer<1,0>(t);
}

template< int Limit, int Levels,  typename T>
void filled_reducer(T& t)
{
  using namespace fas::testing;
  using namespace wrtstat;
  reducer_options ro;
  ro.reducer_limit = Limit;
  ro.reducer_levels = Levels;
  reducer r(ro);
  t << is_false<expect>( r.filled() ) << FAS_FL;
  int value = 0;
  std::vector<int> values;

  for (int i3=0; i3 < 2; ++i3)
  {
    for (int i2=0; i2 < Levels; ++i2)
    {
      for (int i1=0; i1 < Limit; ++i1)
      {
        r.add( ++value, 2 );
        values.push_back(value);
        //avg = (avg + value)/2;
      }
    }
  }
  
  int avg = std::accumulate(values.begin(), values.end(), 0 ) / static_cast<int>( values.size() );
  
  // Заполнили все доступные массивы в первой итерации i3
  t << is_true<expect>( r.filled() ) << FAS_FL;
  // Суммарный размер массивов при полном заполнении = limit*levels
  t << equal<expect, size_t>( r.size(), ro.reducer_limit*ro.reducer_levels ) << FAS_FL;
  // Суммарный вызов add * 2 (передавали count == 2 )
  t << equal<expect, size_t>( r.total_count(), value*2 ) << FAS_FL;
  t << message("values.size=") << values.size() << " r.total_count()=" << r.total_count();
  // Расчетное количество выброшенных значений при прореживании (останется только массив длиной ro.limit)
  t << equal<expect, size_t>( r.lossy_count(), r.total_count() - ro.reducer_limit ) << FAS_FL;
  // Минимальное значение
  t << equal<expect, size_t>( r.min(), 1 ) << FAS_FL;
  // Текущее максимальное значение
  t << equal<expect, size_t>( r.max(), value ) << FAS_FL;

  auto res = r.detach();
  t << is_true<assert>( res!=nullptr ) << FAS_FL;
  t << stop;

  t << equal<expect, long>( res->min, 1 ) << FAS_FL;
  t << equal<expect, long>( res->max, value ) << FAS_FL;
  t << equal<expect, long>( res->count, value*2 ) << FAS_FL;
  t << equal<expect, long>( res->lossy, size_t(value)*2 - ro.reducer_limit ) << FAS_FL;
  t << equal<expect, long>( res->avg, avg ) << FAS_FL;
  t << equal<expect, long>( res->data.size(), ro.reducer_limit ) << FAS_FL;
  /*for ( auto i : res->data)
    t << message("A: ") << i;*/
  r.clear();
  t << is_false<expect>( r.filled() ) << FAS_FL;
  t << equal<expect, size_t>( r.size(), 0 ) << FAS_FL;
  t << equal<expect, size_t>( r.total_count(), 0 ) << FAS_FL;
  t << equal<expect, size_t>( r.lossy_count(), 0 ) << FAS_FL;
  t << equal<expect, size_t>( r.min(), 0 ) << FAS_FL;
  t << equal<expect, size_t>( r.max(), 0 ) << FAS_FL;
  res = r.detach();
  t << is_true<assert>( res==nullptr ) << FAS_FL;
  t << stop;
  
  // count == 0
  value = 0;
  values.clear();
  //avg = 0;

  for (int i3=0; i3 < 2; ++i3)
  {
    for (int i2=0; i2 < Levels; ++i2)
    {
      for (int i1=0; i1 < Limit; ++i1)
      {
        r.add( ++value, 0 );
        //avg = (avg + value)/2;
        values.push_back(value);
      }
    }
  }

  avg = std::accumulate(values.begin(), values.end(), 0 ) / static_cast<int>( values.size() );
  
  t << is_true<expect>( r.filled() ) << FAS_FL;
  t << equal<expect, size_t>( r.size(), ro.reducer_limit*ro.reducer_levels ) << FAS_FL;
  t << equal<expect, size_t>( r.total_count(), 0 ) << FAS_FL;
  t << equal<expect, size_t>( r.lossy_count(), size_t(value) - ro.reducer_limit ) << FAS_FL;
  t << equal<expect, size_t>( r.min(), 1 ) << FAS_FL;
  t << equal<expect, size_t>( r.max(), value  ) << FAS_FL;

  res = r.detach();
  t << is_true<assert>( res!=nullptr ) << FAS_FL;
  t << stop;

  t << equal<expect, int>( res->min, 1 ) << FAS_FL;
  t << equal<expect, int>( res->max, value ) << FAS_FL;
  t << equal<expect, int>( res->count, 0 ) << FAS_FL;
  t << equal<expect, int>( res->lossy, size_t(value) - ro.reducer_limit ) << FAS_FL;
  t << equal<expect, int>( res->avg, avg ) << FAS_FL;
  t << equal<expect, int>( res->data.size(), ro.reducer_limit ) << FAS_FL;
  /*for ( auto i : res->data)
    t << message("B: ") << i;*/
}

UNIT(reducer_1_1, "")
{
  filled_reducer<1,1>(t);
}

UNIT(reducer_1_2, "")
{
  filled_reducer<1,2>(t);
}

UNIT(reducer_2_1, "")
{
  filled_reducer<2,1>(t);
}

UNIT(reducer_4_8, "")
{
  filled_reducer<4,8>(t);
}

UNIT(reducer_8_4, "")
{
  filled_reducer<8,4>(t);
}

template< int Limit, int Levels,  typename T>
void filled_reducer_reducer(T& t)
{
  using namespace fas::testing;
  using namespace wrtstat;
  reducer_options ro;
  ro.reducer_limit = Limit;
  ro.reducer_levels = Levels;
  reducer r0(ro);
  reducer r(ro);
  t << is_false<expect>( r.filled() ) << FAS_FL;
  int value = 0;
  std::vector<int> values;
  std::vector<int> values_avg;

  for (int i3=0; i3 < Levels; ++i3)
  {
    for (int i2=0; i2 < Levels; ++i2)
    {
      for (int i1=0; i1 < Limit; ++i1)
      {
        r0.add( ++value, 2 );
        values.push_back(value);
        //avg = (avg + value)/2;
      }
    };
    if ( auto p = r0.detach() )
    {
      /*for ( int i = 0 ; i < Levels; ++i)
        values_avg.push_back( static_cast<int>(p->avg));
        */
      std::copy(p->data.begin(), p->data.end(), std::back_inserter(values_avg));
      
      t << message("current lossy=") << p->lossy << " count=" << p->count << " size=" << p->data.size() << " avg=" << p->avg;
      r.add(*p);
    }
    else
      t << error("empty detach") << FAS_FL;
    r0.clear();
  }
  
  int avg_real = std::accumulate(values.begin(), values.end(), 0 ) / static_cast<int>( values.size() );
  int avg = std::accumulate(values_avg.begin(), values_avg.end(), 0 ) / static_cast<int>( values_avg.size() );
  t << message("avg=") << avg << " true avg=" << avg_real;
  // Заполнили все доступные массивы в первой итерации i3
  t << is_true<expect>( r.filled() ) << FAS_FL;
  // Суммарный размер массивов при полном заполнении = limit*levels
  t << equal<expect, size_t>( r.size(), ro.reducer_limit*ro.reducer_levels ) << FAS_FL;
  // Суммарный вызов add * 2 (передавали count == 2 )
  t << equal<expect, size_t>( r.total_count(), value*2 ) << FAS_FL;
  t << message("values.size=") << values.size() << " r.total_count()=" << r.total_count();
  // Расчетное количество выброшенных значений при прореживании (останется только массив длиной ro.limit)
  t << equal<expect, size_t>( r.lossy_count(), r.total_count() - ro.reducer_limit ) << FAS_FL;
  // Минимальное значение
  t << equal<expect, size_t>( r.min(), 1 ) << FAS_FL;
  // Текущее максимальное значение
  t << equal<expect, size_t>( r.max(), value ) << FAS_FL;

  auto res = r.detach();
  t << is_true<assert>( res!=nullptr ) << FAS_FL;
  t << stop;

  t << equal<expect, long>( res->min, 1 ) << FAS_FL;
  t << equal<expect, long>( res->max, value ) << FAS_FL;
  t << equal<expect, long>( res->count, value*2 ) << FAS_FL;
  t << equal<expect, long>( res->lossy, size_t(value)*2 - ro.reducer_limit ) << FAS_FL;
  t << equal<expect, long>( res->avg, avg ) << FAS_FL;
  t << equal<expect, long>( res->data.size(), ro.reducer_limit ) << FAS_FL;
  /*for ( auto i : res->data)
    t << message("A: ") << i;*/
  r.clear();
  t << is_false<expect>( r.filled() ) << FAS_FL;
  t << equal<expect, size_t>( r.size(), 0 ) << FAS_FL;
  t << equal<expect, size_t>( r.total_count(), 0 ) << FAS_FL;
  t << equal<expect, size_t>( r.lossy_count(), 0 ) << FAS_FL;
  t << equal<expect, size_t>( r.min(), 0 ) << FAS_FL;
  t << equal<expect, size_t>( r.max(), 0 ) << FAS_FL;
  res = r.detach();
  t << is_true<assert>( res==nullptr ) << FAS_FL;
  t << stop;
  
  // count == 0
  value = 0;
  values.clear();
  //avg = 0;

  for (int i3=0; i3 < 2; ++i3)
  {
    for (int i2=0; i2 < Levels; ++i2)
    {
      for (int i1=0; i1 < Limit; ++i1)
      {
        r.add( ++value, 0 );
        //avg = (avg + value)/2;
        values.push_back(value);
      }
    }
  }

  avg = std::accumulate(values.begin(), values.end(), 0 ) / static_cast<int>( values.size() );
  
  t << is_true<expect>( r.filled() ) << FAS_FL;
  t << equal<expect, size_t>( r.size(), ro.reducer_limit*ro.reducer_levels ) << FAS_FL;
  t << equal<expect, size_t>( r.total_count(), 0 ) << FAS_FL;
  t << equal<expect, size_t>( r.lossy_count(), size_t(value) - ro.reducer_limit ) << FAS_FL;
  t << equal<expect, size_t>( r.min(), 1 ) << FAS_FL;
  t << equal<expect, size_t>( r.max(), value  ) << FAS_FL;

  res = r.detach();
  t << is_true<assert>( res!=nullptr ) << FAS_FL;
  t << stop;

  t << equal<expect, int>( res->min, 1 ) << FAS_FL;
  t << equal<expect, int>( res->max, value ) << FAS_FL;
  t << equal<expect, int>( res->count, 0 ) << FAS_FL;
  t << equal<expect, int>( res->lossy, size_t(value) - ro.reducer_limit ) << FAS_FL;
  t << equal<expect, int>( res->avg, avg ) << FAS_FL;
  t << equal<expect, int>( res->data.size(), ro.reducer_limit ) << FAS_FL;
  /*for ( auto i : res->data)
    t << message("B: ") << i;*/
}

UNIT(reducer_reducer_1_1, "")
{
  filled_reducer_reducer<1,1>(t);
}

UNIT(reducer_reducer_1_2, "")
{
  filled_reducer_reducer<1,2>(t);
}

UNIT(reducer_reducer_2_1, "")
{
  filled_reducer_reducer<2,1>(t);
}

UNIT(reducer_reducer_4_8, "")
{
  filled_reducer_reducer<4,8>(t);
}

UNIT(reducer_reducer_8_4, "")
{
  filled_reducer_reducer<8,4>(t);
}

template< int Limit, int Levels,  int Tail, typename T>
void non_filled_reducer(T& t)
{
  using namespace fas::testing;
  using namespace wrtstat;
  reducer_options ro;
  ro.reducer_limit = Limit;
  ro.reducer_levels = Levels;
  reducer r(ro);
  int value = 0;
  std::vector<int> values;

  for (int i2=0; i2 < Levels - 1; ++i2)
  {
    for (int i1=0; i1 < Limit; ++i1)
    {
      r.add( ++value, 1 );
      values.push_back(value);
    }
  }

  for (int i3=0; i3 < Tail; ++i3)
  {
    r.add( ++value, 1 );
    values.push_back(value);
  }
  
  int avg = std::accumulate(values.begin(), values.end(), 0 ) / static_cast<int>( values.size() );
  
  // Заполнили все доступные массивы в первой итерации i3
  t << is_false<expect>( r.filled() ) << FAS_FL;
  // Суммарный размер массивов при полном заполнении = limit*levels
  t << equal<expect, size_t>( r.size(), ro.reducer_limit*(ro.reducer_levels-1) + Tail ) << FAS_FL;
  // Суммарный вызов add * 2 (передавали count == 2 )
  t << equal<expect, size_t>( r.total_count(), value ) << FAS_FL;
  // Расчетное количество выброшенных значений при прореживании (останется только массив длиной ro.limit)
  t << equal<expect, size_t>( r.lossy_count(), r.total_count() - ro.reducer_limit ) << FAS_FL;
  // Минимальное значение
  t << equal<expect, size_t>( r.min(), 1 ) << FAS_FL;
  // Текущее максимальное значение
  t << equal<expect, size_t>( r.max(), value ) << FAS_FL;

  auto res = r.detach();
  t << is_true<assert>( res!=nullptr ) << FAS_FL;
  t << stop;

  t << equal<expect, int>( res->min, 1 ) << FAS_FL;
  t << equal<expect, int>( res->max, value ) << FAS_FL;
  t << equal<expect, int>( res->count, value ) << FAS_FL;
  t << equal<expect, int>( res->lossy, size_t(value) - ro.reducer_limit ) << FAS_FL;
  t << equal<expect, int>( res->avg, avg ) << FAS_FL;
  t << equal<expect, int>( res->data.size(), ro.reducer_limit ) << FAS_FL;
}

UNIT(nf_reducer_4_8_2, "")
{
  non_filled_reducer<4,8,2>(t);
}

UNIT(nf_reducer_43_29_13, "")
{
  non_filled_reducer<43,29,13>(t);
}

UNIT(nf_reducer_29_43_1, "")
{
  non_filled_reducer<29,43,1>(t);
}

UNIT(nf_reducer_1600_2_1500, "")
{
  non_filled_reducer<1600,2,1500>(t);
}

template< int Limit, int Levels,  int Size, typename T>
void array_reducer(T& t)
{
  using namespace fas::testing;
  using namespace wrtstat;
  reducer_options ro;
  ro.reducer_limit = Limit;
  ro.reducer_levels = Levels;
  reducer r(ro);
  int value = 0;
  std::vector<int> values;

  data_type data;
  for (int i=0; i < Size;  ++i)
  {
    data.push_back( ++value );
    values.push_back(value);
  }
  r.add( data );
  int avg = std::accumulate(values.begin(), values.end(), 0 ) / static_cast<int>( values.size() );
  // Заполнили все доступные массивы в первой итерации i3
  if ( Size < Limit*Levels )
    t << is_false<expect>( r.filled() ) << FAS_FL;
  else
    t << is_true<expect>( r.filled() ) << FAS_FL;
  // Суммарный размер массивов при полном заполнении = limit*levels
  int size = Levels*Limit <  Size ? Levels*Limit : Size ;
  t << equal<expect, size_t>( r.size(), size ) << FAS_FL;
  // Суммарный вызов add * 2 (передавали count == 2 )
  t << equal<expect, size_t>( r.total_count(), value ) << FAS_FL;
  // Расчетное количество выброшенных значений при прореживании (останется только массив длиной ro.limit)
  int lossy = Limit < Size ? Size - Limit : 0;
  t << equal<expect, size_t>( r.lossy_count(), lossy ) << "[" << Limit << "," << Levels << "," << Size << "]" << FAS_FL;
  // Минимальное значение
  t << equal<expect, size_t>( r.min(), 1 ) << FAS_FL;
  // Текущее максимальное значение
  t << equal<expect, size_t>( r.max(), value ) << FAS_FL;

  auto res = r.detach();
  t << is_true<assert>( res!=nullptr ) << FAS_FL;
  t << stop;

  t << equal<expect, int>( res->min, 1 ) << FAS_FL;
  t << equal<expect, int>( res->max, value ) << FAS_FL;
  t << equal<expect, int>( res->count, value ) << FAS_FL;
  t << equal<expect, int>( res->lossy, lossy ) << FAS_FL;
  t << equal<expect, int>( res->avg, avg ) << FAS_FL;
  int data_size = Size < Limit ? Size : Limit;
  t << equal<expect, int>( res->data.size(), data_size ) << FAS_FL;
}

UNIT(array_reducer_1_2_3, "")
{
  array_reducer<1,2,3>(t);
}

UNIT(array_reducer_1_2_144, "")
{
  array_reducer<1,2,144>(t);
}

UNIT(array_reducer_43_29_13, "")
{
  array_reducer<43,29,13>(t);
}

UNIT(array_reducer_33_11_1333, "")
{
  array_reducer<33,11,1333>(t);
}

// Эталон: уровни по limit значений, каждый сортируется, позиция i берется
// с уровня i % N (ранг i). Если в последнем неполном уровне нет ранга i,
// берется ранг i нулевого уровня.
std::vector<wrtstat::value_type> reference_reduce(
  const std::vector<wrtstat::value_type>& in, size_t limit, size_t levels)
{
  std::vector<std::vector<wrtstat::value_type>> lv;
  for ( size_t k = 0; k < in.size() && lv.size() < levels; k += limit )
  {
    lv.emplace_back( in.begin() + std::ptrdiff_t(k), in.begin() + std::ptrdiff_t(std::min(in.size(), k + limit)) );
    std::sort( lv.back().begin(), lv.back().end() );
  }
  std::vector<wrtstat::value_type> out;
  if ( lv.size() < 2 )
    return out;
  for ( size_t i = 0; i < limit; ++i )
  {
    size_t l = i % lv.size();
    if ( i >= lv[l].size() )
      l = 0;
    out.push_back( lv[l][i] );
  }
  return out;
}

std::vector<wrtstat::value_type> random_values(size_t count, unsigned seed)
{
  std::mt19937 gen(seed);
  std::vector<wrtstat::value_type> v;
  for ( size_t i = 0; i < count; ++i )
    v.push_back( static_cast<wrtstat::value_type>( gen() % 100000 ) );
  return v;
}

std::vector<wrtstat::value_type> reduce_with(
  wrtstat::reducer_options::mode m, size_t limit, size_t levels,
  const std::vector<wrtstat::value_type>& in)
{
  wrtstat::reducer_options ro;
  ro.reducer_limit = limit;
  ro.reducer_levels = levels;
  ro.reducer_mode = m;
  ro.initial_mode = m;
  wrtstat::reducer r(ro);
  for ( auto v : in )
    r.add( v, 1 );
  return r.detach()->data;
}

// Режимы sorting и nth обязаны давать один и тот же набор значений,
// совпадающий с эталоном (диагональная выборка из отсортированных уровней)
UNIT(reducer_nth_equals_sorting, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  struct config { size_t limit, levels, total; };
  const config configs[] = {
    {8, 2, 16}, {8, 3, 24}, {8, 3, 20}, {8, 3, 17}, {16, 4, 64}, {64, 8, 512},
    {64, 8, 300}, {64, 8, 70}, {100, 5, 500}, {128, 16, 2048}, {33, 7, 150}, {32, 4, 1000},
    {7, 5, 33}, {50, 32, 1500}, {64, 40, 2600}, {1, 3, 3}, {3, 2, 4}
  };
  for ( const config& c : configs )
  {
    for ( unsigned seed = 1; seed <= 10; ++seed )
    {
      auto in = random_values( c.total, seed );
      auto expected = reference_reduce( in, c.limit, c.levels );
      auto sorting = reduce_with( reducer_options::mode::sorting, c.limit, c.levels, in );
      auto nth = reduce_with( reducer_options::mode::nth, c.limit, c.levels, in );
      t << equal<expect>( sorting == expected, true ) << "sorting limit=" << c.limit << " levels=" << c.levels << " total=" << c.total << " seed=" << seed << FAS_FL;
      t << equal<expect>( nth == expected, true ) << "nth limit=" << c.limit << " levels=" << c.levels << " total=" << c.total << " seed=" << seed << FAS_FL;
    }
  }
}

// Окно из values с заданными опциями; возвращает результат detach()
wrtstat::reducer::reduced_ptr reservoir_window(
  wrtstat::reducer_options::mode m, size_t limit, size_t levels, bool reservoir,
  const std::vector<wrtstat::value_type>& in)
{
  using namespace wrtstat;
  reducer_options ro;
  ro.reducer_limit = limit;
  ro.reducer_levels = levels;
  ro.reducer_mode = m;
  ro.initial_mode = m;
  ro.reservoir = reservoir;
  reducer r(ro);
  for ( auto v : in )
    r.add( v, 1 );
  return r.detach();
}

// Резервуар: при переполнении lossy равен числу значений, не попавших в выборку
UNIT(reducer_reservoir_lossy, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  const size_t total = 5000;
  std::vector<value_type> in;
  for ( size_t i = 0; i < total; ++i )
    in.push_back( static_cast<value_type>( i ) );
  for ( auto m : { reducer_options::mode::sorting, reducer_options::mode::nth } )
  {
    auto res = reservoir_window( m, 64, 8, true, in );
    t << is_true<assert>( res != nullptr ) << FAS_FL;
    t << stop;
    t << equal<expect, size_t>( res->data.size(), 64ul ) << FAS_FL;
    t << equal<expect, size_t>( res->count, total ) << FAS_FL;
    t << equal<expect, size_t>( res->lossy, total - 64 ) << FAS_FL;
  }
}

// Тренд внутри окна (значение = номер, окно в 50 раз больше ёмкости):
// резервуар представляет все окно, без него выборка только из начала
UNIT(reducer_reservoir_trend, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  const size_t total = 50 * 64 * 8;
  std::vector<value_type> in;
  for ( size_t i = 0; i < total; ++i )
    in.push_back( static_cast<value_type>( i ) );

  for ( auto m : { reducer_options::mode::sorting, reducer_options::mode::nth } )
  {
    auto res = reservoir_window( m, 64, 8, true, in );
    t << is_true<assert>( res != nullptr ) << FAS_FL;
    t << stop;
    auto sorted = res->data;
    std::sort( sorted.begin(), sorted.end() );
    const double median = static_cast<double>( sorted[ sorted.size() / 2 ] );
    t << is_true<expect>( std::abs( median - static_cast<double>( total ) / 2.0 ) < 0.05 * static_cast<double>( total ) ) << "median=" << median << FAS_FL;
    t << is_true<expect>( static_cast<double>( sorted.back() ) > 0.9 * static_cast<double>( total ) ) << FAS_FL;

    // Без резервуара та же выборка остается из первых 512 значений
    auto plain = reservoir_window( m, 64, 8, false, in );
    t << is_true<assert>( plain != nullptr ) << FAS_FL;
    t << stop;
    t << is_true<expect>( *std::max_element( plain->data.begin(), plain->data.end() ) < 512 ) << FAS_FL;
  }
}

// Качество резервуара по многим окнам: ошибка медианы не должна иметь смещения
// и должна быть близка к режиму nth (в sorting уровни после замен пересортировываются)
UNIT(reducer_reservoir_quality, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  const size_t limit = 1024, levels = 8;
  const size_t total = 20 * limit * levels;
  const int windows = 100;
  const double range = 100000.0;

  for ( auto m : { reducer_options::mode::sorting, reducer_options::mode::nth } )
  {
    double sq = 0.0, bias = 0.0;
    for ( int w = 0; w < windows; ++w )
    {
      std::mt19937_64 gen( 1000 + static_cast<unsigned long long>( w ) );
      std::vector<value_type> in( total );
      for ( auto& v : in )
        v = static_cast<value_type>( gen() % 100000 );
      std::vector<value_type> truth = in;
      std::sort( truth.begin(), truth.end() );

      auto res = reservoir_window( m, limit, levels, true, in );
      auto sample = res->data;
      std::sort( sample.begin(), sample.end() );
      const double err = ( static_cast<double>( sample[ sample.size() / 2 ] )
                         - static_cast<double>( truth[ truth.size() / 2 ] ) ) / range;
      sq += err * err;
      bias += err;
    }
    const double rmse = std::sqrt( sq / windows );
    t << is_true<expect>( rmse < 0.01 ) << "rmse=" << rmse << FAS_FL;
    t << is_true<expect>( std::abs( bias / windows ) < 0.003 ) << "bias=" << bias / windows << FAS_FL;
  }
}

// Резервуар детерминирован: одинаковый поток дает одинаковый результат,
// а копия reducer (get_reduced) повторяет состояние генератора
UNIT(reducer_reservoir_deterministic, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  std::vector<value_type> in;
  for ( size_t i = 0; i < 3000; ++i )
    in.push_back( static_cast<value_type>( (i * 7919) % 10007 ) );

  for ( auto m : { reducer_options::mode::sorting, reducer_options::mode::nth } )
  {
    auto a = reservoir_window( m, 64, 8, true, in );
    auto b = reservoir_window( m, 64, 8, true, in );
    t << is_true<assert>( a != nullptr && b != nullptr ) << FAS_FL;
    t << stop;
    t << is_true<expect>( a->data == b->data ) << FAS_FL;

    reducer_options ro;
    ro.reducer_limit = 64;
    ro.reducer_levels = 8;
    ro.reducer_mode = m;
    ro.initial_mode = m;
    ro.reservoir = true;
    reducer r( ro );
    for ( auto v : in )
      r.add( v, 1 );
    auto copy = r.get_reduced();
    auto orig = r.detach();
    t << is_true<assert>( copy != nullptr && orig != nullptr ) << FAS_FL;
    t << stop;
    t << is_true<expect>( copy->data == orig->data ) << FAS_FL;
  }
}

// Данные 0,100,0,100,... не должны ломаться при сжатии (оба режима)
UNIT(reducer_moire_pattern, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  std::vector<value_type> in;
  for ( size_t i = 0; i < 640; ++i )
    in.push_back( i % 2 == 0 ? 0 : 100 );
  for ( auto m : { reducer_options::mode::sorting, reducer_options::mode::nth } )
  {
    auto out = reduce_with( m, 64, 8, in );
    t << equal<expect>( out.size(), 64ul ) << FAS_FL;
    size_t zeros = static_cast<size_t>( std::count( out.begin(), out.end(), 0 ) );
    t << equal<expect>( zeros, 32ul ) << FAS_FL;
  }
}

// get_reduced() на копии должен давать тот же результат, что и detach()
// на оригинале, даже если режим переключился адаптивно
UNIT(reducer_clone_keeps_mode, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  reducer_options ro;
  ro.reducer_limit = 64;
  ro.reducer_levels = 8;
  ro.reducer_mode = reducer_options::mode::adapt;
  ro.initial_mode = reducer_options::mode::sorting;
  reducer r(ro);
  // Первое окно в режиме sorting, после reduce режим становится nth
  for ( auto v : random_values( 512, 1 ) )
    r.add( v, 1 );
  r.detach();

  auto in = random_values( 512, 2 );
  for ( auto v : in )
    r.add( v, 1 );
  auto copy = r.get_reduced();
  auto original = r.detach();
  t << is_true<assert>( copy!=nullptr && original!=nullptr ) << FAS_FL;
  t << equal<expect>( copy->data == original->data, true ) << FAS_FL;
  t << equal<expect>( original->data == reference_reduce( in, 64, 8 ), true ) << FAS_FL;
}

}

BEGIN_SUITE(reducer, "")
  ADD_UNIT(empty_reducer_0_0)
  ADD_UNIT(empty_reducer_0_1)
  ADD_UNIT(empty_reducer_1_0)
  ADD_UNIT(reducer_1_1)
  ADD_UNIT(reducer_1_2)
  ADD_UNIT(reducer_2_1)
  ADD_UNIT(reducer_4_8)
  ADD_UNIT(reducer_8_4)
  ADD_UNIT(reducer_reducer_1_1)
  ADD_UNIT(reducer_reducer_1_2)
  ADD_UNIT(reducer_reducer_2_1)
  ADD_UNIT(reducer_reducer_4_8)
  ADD_UNIT(reducer_reducer_8_4)
  ADD_UNIT(nf_reducer_4_8_2)
  ADD_UNIT(nf_reducer_43_29_13)
  ADD_UNIT(nf_reducer_29_43_1)
  ADD_UNIT(nf_reducer_1600_2_1500)
  ADD_UNIT(array_reducer_1_2_3)
  ADD_UNIT(array_reducer_1_2_144)
  ADD_UNIT(array_reducer_43_29_13)
  ADD_UNIT(array_reducer_33_11_1333)
  ADD_UNIT(reducer_nth_equals_sorting)
  ADD_UNIT(reducer_reservoir_lossy)
  ADD_UNIT(reducer_reservoir_trend)
  ADD_UNIT(reducer_reservoir_quality)
  ADD_UNIT(reducer_reservoir_deterministic)
  ADD_UNIT(reducer_moire_pattern)
  ADD_UNIT(reducer_clone_keeps_mode)
END_SUITE(reducer)

