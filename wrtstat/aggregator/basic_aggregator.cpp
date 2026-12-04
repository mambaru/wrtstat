#include "basic_aggregator.hpp"
#include <algorithm>

namespace wrtstat {

basic_aggregator::basic_aggregator(time_type ts_now, const aggregator_options& opt, const allocator& a )
  : _sep(ts_now, opt, a)
  , _outgoing_reduced_size(opt.outgoing_reduced_size)
  , _id( std::make_shared<int>(1) )
{
}

const separator& basic_aggregator::get_separator() const
{
  return this->_sep;
}

time_type basic_aggregator::now(time_type resolution)
{
  return separator::now(resolution);
}

time_type basic_aggregator::now(resolutions resolution)
{
  return separator::now(resolution);
}

time_type basic_aggregator::now()
{
  return _sep.now();
}

bool basic_aggregator::add(time_type ts_now, value_type v, size_type count)
{
  if ( !_enabled )
    return true;

  if ( !_sep.add(ts_now, v, count) )
    return false; // ts_now устарел

  this->aggregate0_();
  return true;
}

bool basic_aggregator::push( time_type ts_now, value_type v, size_type count, const aggregated_handler& handler)
{
  if ( !_enabled )
    return true;
  // ts выравнивается один раз, чтобы граница интервала не сдвинулась между проверкой и добавлением
  ts_now = _sep.get_ts(ts_now);
  if ( handler == nullptr || ts_now < _sep.next_time() )
    return this->add(ts_now, v, count);
  return _sep.push(ts_now, v, count, std::bind(&basic_aggregator::push_handler_,  this, std::placeholders::_1, handler));
}


bool basic_aggregator::add(time_type ts_now, const data_type& v, size_type count)
{
  if ( !_enabled )
    return true;

  if ( !_sep.add(ts_now, v, count) )
    return false; // ts_now устарел

  this->aggregate0_();
  return true;
}

bool basic_aggregator::push( time_type ts_now, const data_type& v, size_type count, const aggregated_handler& handler)
{
  if ( !_enabled )
    return true;

  ts_now = _sep.get_ts(ts_now);
  if ( handler == nullptr || ts_now < _sep.next_time() )
    return this->add(ts_now, v, count);

  return _sep.push(ts_now, v, count, std::bind(&basic_aggregator::push_handler_,  this, std::placeholders::_1, handler));
}

bool basic_aggregator::add( const reduced_data& v)
{
  if ( !_enabled )
    return true;
  if ( !_sep.add(v) )
    return false; // v.ts устарел
  this->aggregate0_();
  return true;
}

bool basic_aggregator::push( const reduced_data& v, const aggregated_handler& handler)
{
  if ( !_enabled )
    return true;

  if ( handler == nullptr || ( v.ts != 0 && _sep.get_ts(v.ts) < _sep.next_time() ) )
    return this->add(v);

  return _sep.push(v, std::bind(&basic_aggregator::push_handler_,  this, std::placeholders::_1, handler));
}


bool basic_aggregator::separate(bool force)
{
  return this->separate(0 /*now*/, nullptr, force);
}

bool basic_aggregator::separate(time_type ts_now, const aggregated_handler& handler, bool force)
{
  bool res = handler == nullptr
    ? _sep.separate(ts_now, nullptr, force)
    : _sep.separate(ts_now, std::bind(&basic_aggregator::push_handler_,  this, std::placeholders::_1, handler), force);
  this->aggregate0_();
  return res;
}

basic_aggregator::aggregated_ptr basic_aggregator::pop()
{
  basic_aggregator::aggregated_ptr res = nullptr;

  if ( _ag_list.empty() )
    return res;

  res = std::move(_ag_list.front() );

  _ag_list.pop_front();

  return res;
}

basic_aggregator::aggregated_ptr basic_aggregator::force_pop()
{
  if ( auto ag = this->aggregate2_(_sep.force_pop()) )
  {
    this->reduce_(ag->data);
    return ag;
  }
  return nullptr;
}

basic_aggregator::aggregated_ptr basic_aggregator::aggregate_current()
{
  if ( auto ag = this->aggregate2_(_sep.get_current()) )
  {
    this->reduce_(ag->data);
    return ag;
  }
  return nullptr;
}

void basic_aggregator::calc_perc(aggregated_data& d)
{
  size_t s = d.data.size();
  if ( s!=0 )
  {
    size_type off = 0;
    d.perc50 = self::nth_(50, off, d.data);
    d.perc80 = self::nth_(80, off, d.data);
    d.perc95 = self::nth_(95, off, d.data);
    d.perc99 = self::nth_(99, off, d.data);
    // после nth_element хвост не упорядочен, последний элемент не обязательно максимальный
    d.perc100 = *std::max_element(d.data.begin() + static_cast<std::ptrdiff_t>(off), d.data.end());
  }
}


void basic_aggregator::enable(bool value)
{
  _enabled = value;
}

size_t basic_aggregator::size() const
{
  return _ag_list.size();
}

size_t basic_aggregator::size(size_t* data_size, size_t* capacity) const
{
  if ( data_size!=nullptr )
  {
    for (const auto& i : _ag_list)
      *data_size += i->data.size();
  }
  if ( capacity!=nullptr )
  {
    for (const auto& i : _ag_list)
      *capacity += i->data.capacity();
  }
  _sep.size(data_size, capacity);
  return this->size();
}


void basic_aggregator::clear( time_type ts_now )
{
  _sep.clear(ts_now);
  _ag_list.clear();
  // новый идентификатор: старые pusher'ы отключаются, новые работают
  _id = std::make_shared<int>(1);
}

value_type basic_aggregator::nth_(size_type perc, size_type& off, data_type& d)
{
  data_type::iterator beg = d.begin() + static_cast<std::ptrdiff_t>(off);
  data_type::iterator nth = d.begin() + static_cast<std::ptrdiff_t>( d.size()*perc/100 );
  if ( nth < beg )
    return *beg;

  std::nth_element(beg, nth, d.end());
  off = static_cast<size_type>( std::distance(d.begin(), nth) );
  return *nth;
}

size_t basic_aggregator::reduce_(data_type& d) const
{
  const size_type n = d.size();
  const size_type m = _outgoing_reduced_size;
  if ( m == 0 || n <= m )
    return 0;

  // Оставляем ровно m элементов с рангами 0, n/m, 2n/m, ... (по возрастанию).
  // Выбор идет по рангам, а не по позициям в массиве, поэтому результат не
  // зависит ни от порядка элементов в d, ни от числа уровней reducer.
  //
  // Для типичных размеров (n <= reducer_limit, m порядка 100) полная сортировка
  // быстрее цепочки std::nth_element (каждый вызов линеен по остатку массива,
  // итого O(n*m)) и не медленнее рекурсивного выбора нескольких рангов.
  std::sort( d.begin(), d.end() );
  for ( size_type k = 0; k < m; ++k )
    d[k] = d[ k * n / m ]; // индекс чтения k*n/m не меньше индекса записи k: нужные элементы не затираются
  d.resize( m );
  return n - m;
}

void basic_aggregator::aggregate0_()
{
  while (auto sep = _sep.pop() )
  {
    aggregated_ptr ag = this->aggregate2_( std::move(sep) );
    this->reduce_(ag->data);
    _ag_list.push_back( std::move(ag) );
  }
}

basic_aggregator::aggregated_ptr basic_aggregator::aggregate2_(reduced_ptr d)
{
  if ( d==nullptr )
    return nullptr;

  self::calc_perc(*d);
  return d;
}

void basic_aggregator::push_handler_( aggregated_ptr ag, aggregated_handler handler)
{
  if ( handler!=nullptr )
  {
    ag = this->aggregate2_( std::move(ag) );
    this->reduce_(ag->data);
    handler(std::move(ag));
  }
}


}
