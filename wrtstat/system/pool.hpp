#pragma once
#include <wrtstat/aggregator/api/types.hpp>
#include <wrtstat/system/allocator.hpp>
#include <wrtstat/system/rwlock.hpp>
#include <vector>
#include <deque>
#include <mutex>

namespace wrtstat {

template<typename MutexType>
class pool
{
public:
  typedef std::deque<data_ptr> data_pool;
  typedef rwlock<MutexType> mutex_type;

public:
  pool(size_type item_size, size_type pool_size)
    : _item_size(item_size)
    , _pool_size(pool_size)
  {
  }

  allocator get_allocator()
  {
    return allocator(
      std::bind(&pool::create, this),
      std::bind(&pool::free, this, std::placeholders::_1)
    );
  }

  pool(const pool&) = delete;
  pool& operator=(const pool&) = delete;

  bool empty() const
  {
    read_lock<mutex_type> lk(_mutex);
    return _pool.empty();
  }

  bool filled() const
  {
    read_lock<mutex_type> lk(_mutex);
    return _pool.size() == _pool_size;
  }


  data_ptr create()
  {
    data_ptr d;
    {
      std::lock_guard<mutex_type> lk(_mutex);
      if ( !_pool.empty() )
      {
        d = std::move(_pool.back());
        _pool.pop_back();
      }
    }

    if ( d == nullptr )
    {
      d = data_ptr(new data_type);
      d->reserve(_item_size);
    }
    return d;
  }

  data_ptr free( data_ptr d )
  {
    if ( d == nullptr )
      return nullptr;

    if ( this->filled() )
      return d;

    d->clear();
    if ( d->capacity() > _item_size )
      d->shrink_to_fit();
    d->reserve(_item_size);

    std::lock_guard<mutex_type> lk(_mutex);
    if ( _pool.size() >= _pool_size )
      return d;
    _pool.push_back( std::move(d) );
    return nullptr;
  }

private:
  size_type _item_size;
  size_type _pool_size;
  data_pool _pool;
  mutable mutex_type _mutex;
};

}
