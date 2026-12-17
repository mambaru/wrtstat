#include <wrtstat/aggregator/reducer.hpp>

namespace wrtstat {

namespace{
static const size_t MagicModeNumber = 16UL;
// Фиксированное начальное состояние: результат резервуара воспроизводим
const uint64_t ReservoirSeed = 0x9E3779B97F4A7C15ULL;

inline uint64_t next_random( uint64_t& state )
{
  // xorshift64*: несколько сдвигов и умножение, без деления
  state ^= state >> 12;
  state ^= state << 25;
  state ^= state >> 27;
  return state * 2685821657736338717ULL;
}
}

reducer::reducer(const reducer_options& opt, const allocator& a  )
  : _opt( opt )
  , _allocator( a )
  , _rng( ReservoirSeed )
{
  // Если число уровней меньше 1/16, то в nth режим никогда не переключится
  if ( opt.reducer_mode == reducer_options::mode::adapt )
  {
    if ( _opt.reducer_levels == 0 || _opt.reducer_limit/_opt.reducer_levels  > MagicModeNumber )
      _opt.reducer_mode = reducer_options::mode::sorting;
    else if ( opt.initial_mode == reducer_options::mode::adapt )
      _current_mode = reducer_options::mode::nth;
    else
      _current_mode = reducer_options::mode::sorting;
  }
  else if ( opt.reducer_mode == reducer_options::mode::nth )
    _current_mode = reducer_options::mode::nth;
  // по умолчанию _current_mode=sorting

}

std::unique_ptr<reducer> reducer::clone()
{
  std::unique_ptr<reducer> cln = std::unique_ptr<reducer>( new reducer(_opt, _allocator) );
  // Режим должен совпадать с тем, в котором накапливались данные:
  // в sorting-режиме reduce() считает уровни отсортированными
  cln->_current_mode = _current_mode;
  cln->_empty = _empty;
  cln->_min = _min;
  cln->_max = _max;
  cln->_lossy_count = _lossy_count;
  cln->_total_count = _total_count;
  cln->_average_count = _average_count;
  cln->_average = _average;
  cln->_rng = _rng;
  cln->_resampled = _resampled;
  for (const auto& d : this->_data )
    cln->_data.push_back( data_ptr( new data_type(*d) ) );
  return cln;
}

size_t reducer::lossy_count() const
{
  if ( _data.size() < 2 )
    return _lossy_count;
  return _lossy_count + _opt.reducer_limit*( _data.size() - 2 ) + _data.back()->size();

}

size_t reducer::total_count() const
{
  return _total_count;
}

size_t reducer::levels() const
{
  return _opt.reducer_levels;
}

value_type reducer::max() const
{
  return _max == std::numeric_limits<value_type>::min() ? 0 : _max;
}

value_type reducer::min() const
{
  return _min == std::numeric_limits<value_type>::max() ? 0 : _min;
}

size_t reducer::size() const
{
  size_t result = 0;
  for ( auto& p : _data )
  {
    if ( p!=nullptr )
      result += p->size();
  }
  return result;
}

size_t reducer::capacity() const
{
  size_t result = 0;
  for ( auto& p : _data )
  {
    if ( p!=nullptr )
      result += p->capacity();
  }
  return result;
}


bool reducer::filled() const
{
  if ( _opt.reducer_levels == 0 || _opt.reducer_limit==0)
    return true;

  if ( _data.empty() )
    return false;

  return _data.size()==_opt.reducer_levels && _data.back()->size()==_opt.reducer_limit;
}

void reducer::clear()
{
  _empty = true;
  _min = std::numeric_limits<value_type>::max();
  _max = std::numeric_limits<value_type>::min();
  _average = 0.0;
  _average_count = 0;
  _lossy_count = 0;
  _total_count = 0;
  _data.clear();
  _rng = ReservoirSeed;
  _resampled = false;
}

void reducer::minmax(value_type v)
{
  _min = std::min(_min, v);
  _max = std::max(_max, v);
}

void reducer::add( value_type v, size_t count)
{
  _empty = false;
  this->add_(v);
  _total_count += count;
  if ( count > 1)
    _lossy_count += count - 1;
}

void reducer::add( const data_type& values, size_t count)
{
  _empty = false;
  for (value_type v : values)
    this->add_(v);
  _total_count += count;
  if ( values.size() < count )
    _lossy_count += count - values.size();

}

void reducer::add( const data_type& values)
{
  this->add( values, values.size() );
}

void reducer::add( std::initializer_list<value_type> values )
{
  for (value_type v : values)
    this->add_(v);
  _empty = false;
  _total_count += values.size();
}

void reducer::add( const reduced_data& v )
{
  // Не используем _lossy_count += v.lossy;
  // а считаем как разницу v.count и v.data.size()
  this->add( v.data, v.count);
  if ( v.min != 0 )
    this->minmax( v.min );
  if ( v.max != 0 )
    this->minmax( v.max );
}

reducer::reduced_ptr reducer::get_reduced()
{
  auto tmp = this->clone();
  return tmp->detach();
}

reducer::reduced_ptr reducer::detach()
{
  reducer::reduced_ptr res = nullptr;
  if ( _empty )
    return res;

  res = reduced_ptr(new reduced_type);
  this->reduce();
  if ( !_data.empty() )
    _data.front()->swap(res->data);
  res->avg = static_cast<value_type>(_average);
  res->count = _total_count;
  res->lossy = _lossy_count;
  res->max = _max;
  res->min = _min;
  this->clear();
  return res;
}

bool reducer::empty() const
{
  return _empty;
}

namespace {

/*
 * Расставляет на позициях ranks[klo ... khi) элементы соответствующих рангов
 * (ranks строго возрастает, все ранги лежат в [first, last)).
 *
 * Выбираем средний из запрошенных рангов через std::nth_element, после чего
 * все, что левее, не больше, а все, что правее, не меньше. Поэтому левые ранги
 * ищутся только в [first, rank), а правые только в [rank + 1, last).
 * Каждый уровень рекурсии обходит массив один раз, итого O(n log k) для k рангов
 * (цепочка nth_element по возрастающим рангам дала бы O(n * k)).
 */
void select_ranks(value_type* data, size_t first, size_t last,
                  const size_t* ranks, size_t klo, size_t khi)
{
  if ( klo >= khi )
    return;
  const size_t kmid = klo + (khi - klo) / 2;
  const size_t rank = ranks[kmid];
  std::nth_element( data + first, data + rank, data + last );
  select_ranks( data, first, rank, ranks, klo, kmid );
  select_ranks( data, rank + 1, last, ranks, kmid + 1, khi );
}

}

void reducer::reduce()
{

  if ( _data.empty() )
    return;

  if ( _current_mode == reducer_options::mode::sorting )
  {
    // Резервуар мог заменить значения в уже отсортированных уровнях
    if ( _resampled )
    {
      for ( auto& d : _data )
        std::sort( d->begin(), d->end() );
    }
    else
    {
      std::sort( _data.back()->begin(), _data.back()->end() );
    }
  }
  _resampled = false;

  if ( _data.size() == 1 )
    return;

  // Расчетное становится реальным
  _lossy_count = this->lossy_count();

  // Диагональная выборка: позиция i берется с уровня i % N, ранг i.
  // Последний уровень может быть неполным. Если в нем нет ранга i,
  // берем элемент ранга i нулевого уровня.
  const size_t current_levels = _data.size();
  const size_t limit = _opt.reducer_limit;
  auto level_of = [this, current_levels](size_t i)
  {
    const size_t l = i % current_levels;
    return i < _data[l]->size() ? l : size_t(0);
  };

  if ( _current_mode == reducer_options::mode::nth )
  {
    // Уровни не отсортированы: для каждого уровня собираем нужные ранги
    // (по возрастанию) и выбираем их за один рекурсивный проход.
    std::vector<size_t> offset( current_levels + 1, 0 );
    for ( size_t i = 0; i < limit; ++i )
      ++offset[ level_of(i) + 1 ];
    for ( size_t l = 0; l < current_levels; ++l )
      offset[l + 1] += offset[l];

    std::vector<size_t> ranks( limit );
    std::vector<size_t> fill( offset.begin(), offset.end() - 1 );
    for ( size_t i = 0; i < limit; ++i )
      ranks[ fill[ level_of(i) ]++ ] = i;

    for ( size_t l = 0; l < current_levels; ++l )
    {
      select_ranks( _data[l]->data(), 0, _data[l]->size(),
                    ranks.data() + offset[l], 0, offset[l + 1] - offset[l] );
    }
  }

  // Результат собирается в отдельном буфере, чтобы не затирать
  // еще не прочитанные элементы нулевого уровня.
  data_ptr out = _allocator.create();
  out->resize( limit );
  for ( size_t i = 0; i < limit; ++i )
    (*out)[i] = _data[ level_of(i) ]->at(i);
  _data[0]->swap( *out );
  _allocator.free( std::move(out) );

  if (_opt.reducer_mode == reducer_options::mode::adapt)
  {
    _current_mode = _data.size()==0 || _opt.reducer_limit / _data.size() > MagicModeNumber
      ? reducer_options::mode::sorting
      : reducer_options::mode::nth;
  }

  for ( size_t i = 1; i < _data.size(); ++i)
    _allocator.free( std::move(_data[i]) );

  _data.resize(1);
}

void reducer::add_( value_type v)
{
  _average += ( static_cast<double>(v) - _average) / static_cast<double>( _average_count + 1 );
  ++_average_count;

  this->minmax(v);

  // Если заполнен текущий уровень
  if ( _data.empty() || _data.back()->size() == _opt.reducer_limit  )
  {

    // Создаем новый уровень
    if ( _data.size() == _opt.reducer_levels || _opt.reducer_limit == 0)
    {
      // Лимит уровней закончился
      ++_lossy_count;
      if ( _opt.reservoir && !_data.empty() )
        this->reservoir_( v );
      return;
    }

    if ( _current_mode == reducer_options::mode::sorting && !_data.empty() )
      std::sort( _data.back()->begin(), _data.back()->end() );
    _data.push_back( _allocator.create() );
    _data.back()->reserve(_opt.reducer_limit);
  }

  _data.back()->push_back(v);
}

// Резервуарная выборка (алгоритм R). Все K = limit*levels позиций заняты.
// Значение с номером n (уже учтено в _average_count) попадает в выборку
// с вероятностью K/n: выбирается равномерный j из [0, n), и при j < K
// заменяется сохраненный элемент с позицией j.
void reducer::reservoir_( value_type v )
{
  const size_t limit = _opt.reducer_limit;
  const size_t capacity = limit * _data.size();
  const uint64_t r = next_random( _rng );
  const double u = static_cast<double>( r >> 11 ) * ( 1.0 / 9007199254740992.0 ); // [0, 1)
  const size_t j = static_cast<size_t>( u * static_cast<double>( _average_count ) ); // [0, n)
  if ( j >= capacity )
    return;
  _data[ j / limit ]->at( j % limit ) = v;
  _resampled = true;
}

}
