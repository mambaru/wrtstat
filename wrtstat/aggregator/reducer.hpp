#pragma once
#include <wrtstat/aggregator/api/aggregated_data.hpp>
#include <wrtstat/aggregator/options/reducer_options.hpp>
#include <wrtstat/system/allocator.hpp>
#include <vector>
#include <limits>
#include <memory>
#include <algorithm>
#include <cstdint>


namespace wrtstat {

class reducer
{
public:
  typedef std::vector<data_ptr> data_list;
  typedef aggregated_data reduced_type;
  typedef std::unique_ptr<reduced_type> reduced_ptr;

public:

  explicit reducer(const reducer_options& opt, const allocator& a = allocator() );

  size_t lossy_count() const;

  size_t total_count() const;

  size_t levels() const;

  value_type max() const;

  value_type min() const;
  
  size_t size() const;

  size_t capacity() const;

  bool filled() const;
  
  void clear();

  void minmax(value_type v);

  void add( value_type v, size_t count);

  void add( const data_type& values, size_t count);

  void add( const data_type& values);

  void add( std::initializer_list<value_type> values );
  
  void add( const reduced_data& v );

  reduced_ptr detach();
  
  reduced_ptr get_reduced();

  bool empty() const;

  void reduce();

  std::unique_ptr<reducer> clone();  
private:
  


  void add_( value_type v);
  void reservoir_( value_type v );

private:
  reducer_options _opt;
  reducer_options::mode _current_mode = reducer_options::mode::sorting;
  bool _empty = true;
  value_type _min = std::numeric_limits<value_type>::max();
  value_type _max = std::numeric_limits<value_type>::min();
  // Счетчик отброшенных после заполнения
  size_t _lossy_count = 0;
  size_t _total_count = 0;
  allocator _allocator;
  size_t _average_count = 0;
  double _average = 0.0;
  data_list _data;
  // Состояние генератора резервуара и признак, что уровни могли измениться после сортировки
  uint64_t _rng = 0;
  bool _resampled = false;
};


}
