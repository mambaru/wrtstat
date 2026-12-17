#include <fas/testing.hpp>
#include <wrtstat/wrtstat.hpp>
#include <wrtstat/aggregator/aggregator.hpp>
#include <wrtstat/aggregator/aggregator_mt.hpp>
#include <wrtstat/aggregator/separator.hpp>
#include <wrtstat/multi_aggregator/multi_aggregator.hpp>
#include <wrtstat/multi_packer/basic_packer.hpp>
#include <wrtstat/options/load_options.hpp>
#include <wrtstat/system/dict.hpp>
#include <wrtstat/system/pool.hpp>
#include <wrtstat/system/empty_mutex.hpp>
#include <algorithm>
#include <atomic>
#include <random>
#include <thread>

namespace {

UNIT(zero_step_options, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  wrtstat_options opt;
  std::string err;
  t << is_false<expect>( load_options(R"({"aggregation_step_ts":0})", &opt, &err) ) << FAS_FL;
  t << is_false<expect>( err.empty() ) << FAS_FL;

  separator_options sopt;
  sopt.resolution = resolutions::none;
  sopt.aggregation_step_ts = 0;
  separator sep(0, sopt);
  t << is_true<expect>( sep.add(5, 1, 1) ) << FAS_FL;

  multi_aggregator_options mopt;
  mopt.resolution = resolutions::none;
  mopt.hash_size = 0;
  multi_aggregator agh(mopt);
  reduced_data rd;
  rd.ts = 1;
  rd.count = 1;
  t << is_true<expect>( agh.push("name", rd, nullptr) ) << FAS_FL;

  registry_options ropt;
  ropt.id_step = 0;
  aggregator_registry reg(ropt);
  t << is_true<expect>( reg.create_aggregator("name", 0) != bad_id ) << FAS_FL;
  t << nothing;
}

UNIT(separator_time_jump, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  separator_options opt;
  opt.resolution = resolutions::none;
  opt.aggregation_step_ts = 1;
  separator sep(0, opt);
  t << is_true<expect>( sep.add(0, 1, 1) ) << FAS_FL;

  const time_type far_ts = 1000000000000000000L;
  t << is_true<expect>( sep.add(far_ts, 2, 1) ) << FAS_FL;
  t << equal<expect>( sep.next_time(), far_ts + 1 ) << FAS_FL;
  auto r = sep.pop();
  t << is_true<assert>( r != nullptr ) << FAS_FL;
  t << stop;
  t << equal<expect>( r->ts, 0 ) << FAS_FL;
  t << is_true<expect>( sep.pop() == nullptr ) << FAS_FL;

  separator_options opt10;
  opt10.resolution = resolutions::none;
  opt10.aggregation_step_ts = 10;
  separator sep10(3, opt10);
  t << is_true<expect>( sep10.add(5, 1, 1) ) << FAS_FL;
  t << is_true<expect>( sep10.add(47, 1, 1) ) << FAS_FL;
  t << equal<expect>( sep10.next_time(), 50 ) << FAS_FL;
  t << nothing;
}

UNIT(perc100_is_max, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  aggregator_options opt;
  opt.reducer_levels = 1;
  opt.reducer_limit  = 1000;
  opt.outgoing_reduced_size = 0;
  opt.resolution = resolutions::none;
  opt.aggregation_step_ts = 10;

  for (unsigned seed = 1; seed < 20; ++seed)
  {
    std::vector<value_type> values(1000);
    std::iota(values.begin(), values.end(), 0);
    std::shuffle(values.begin(), values.end(), std::mt19937(seed));

    aggregator ag(0, opt);
    ag.add(0, values, values.size());
    auto s = ag.force_pop();
    t << is_true<assert>( s != nullptr ) << FAS_FL;
    t << stop;
    t << equal<expect>( s->perc100, 999 ) << "seed=" << seed << FAS_FL;
    t << is_true<expect>( s->perc50 <= s->perc80 && s->perc80 <= s->perc95
                          && s->perc95 <= s->perc99 && s->perc99 <= s->perc100 ) << FAS_FL;
    t << equal<expect>( s->perc50, 500 ) << FAS_FL;
    t << equal<expect>( s->perc99, 990 ) << FAS_FL;
  }
  t << nothing;
}

UNIT(pusher_after_clear, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  aggregator_options opt;
  opt.resolution = resolutions::none;
  opt.aggregation_step_ts = 10;

  auto ag = std::make_shared<aggregator_mt>(0, opt);
  auto old_pusher = ag->create_simple_pusher(nullptr);
  ag->clear(0);
  old_pusher(1, 5, 1);
  t << is_true<expect>( ag->force_pop() == nullptr ) << FAS_FL;

  auto pusher = ag->create_simple_pusher(nullptr);
  pusher(1, 5, 1);
  auto s = ag->force_pop();
  t << is_true<assert>( s != nullptr ) << FAS_FL;
  t << stop;
  t << equal<expect, size_t>( s->count, 1ul ) << FAS_FL;
}

UNIT(del_returns_true, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  ::wrtstat::wrtstat::options_type opt;
  opt.resolution = resolutions::none;
  ::wrtstat::wrtstat stat(opt);
  stat.create_aggregator("metric", 0);
  t << is_true<expect>( stat.del("metric") ) << FAS_FL;
  t << is_false<expect>( stat.del("metric") ) << FAS_FL;
}

UNIT(dict_pos2id, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  dict d(3, 5);
  for (const char* name : {"a", "b", "c"})
  {
    ::wrtstat::id_t id = d.create_id(name);
    t << equal<expect>( d.pos2id( d.id2pos(id) ), id ) << name << FAS_FL;
  }

  registry_options opt;
  opt.resolution = resolutions::none;
  opt.aggregation_step_ts = 10;
  opt.id_init = 3;
  opt.id_step = 5;
  aggregator_registry reg(opt);
  ::wrtstat::id_t ida = reg.create_aggregator("a", 0);
  ::wrtstat::id_t idb = reg.create_aggregator("b", 0);
  reg.add(ida, 0, 100, 1);
  reg.add(idb, 0, 200, 1);
  aggregator_registry::named_aggregated_list list;
  reg.force_pop_all(&list);
  t << equal<expect, size_t>( list.size(), 2ul ) << FAS_FL;
  for (const auto& item : list)
  {
    if ( item.first == "a" )
      t << equal<expect>( item.second->max, 100 ) << FAS_FL;
    else if ( item.first == "b" )
      t << equal<expect>( item.second->max, 200 ) << FAS_FL;
    else
      t << is_true<expect>( false ) << "unexpected name: " << item.first << FAS_FL;
  }
}

UNIT(packer_data_limit, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  packer_options opt;
  opt.json_limit = 1 << 20;
  opt.push_limit = 0;
  opt.data_limit = 7;
  opt.json_compact = true;
  opt.name_compact = false;

  size_t max_values = 0;
  basic_packer pt(opt, [&](request::multi_push::ptr req) noexcept
  {
    size_t values = 0;
    for ( const auto &p : req->data)
      values += p.data.size();
    max_values = std::max(max_values, values);
  });

  for (int i = 0; i < 10; ++i)
  {
    auto req = std::make_unique<request::push>();
    req->name = "name" + std::to_string(i);
    req->data = {1, 2, 3, 4, 5};
    pt.push(std::move(req));
  }
  while ( pt.pushout() != 0 );
  t << is_true<expect>( pt.empty() ) << FAS_FL;
  t << equal<expect, size_t>( max_values, 7ul ) << FAS_FL;
}

UNIT(value_point_single_push, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  size_t calls = 0;
  value_meter meter([&calls](time_type, value_type, size_type) noexcept { ++calls; }, resolutions::none);
  {
    auto p = meter.create(5, 1);
    p.push();
  }
  t << equal<expect, size_t>( calls, 1ul ) << FAS_FL;
}

UNIT(reentrant_handler, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  aggregator_options opt;
  opt.resolution = resolutions::none;
  opt.aggregation_step_ts = 10;

  auto ag = std::make_shared<aggregator_mt>(0, opt);
  size_t calls = 0;
  auto handler = [&calls, ag](aggregated_data::ptr) {
    ++calls;
    ag->size();
    ag->add(10, 3, 1);
  };
  ag->push(0, 1, 1, handler);
  ag->push(10, 2, 1, handler);
  t << equal<expect, size_t>( calls, 1ul ) << FAS_FL;
  auto s = ag->force_pop();
  t << is_true<assert>( s != nullptr ) << FAS_FL;
  t << stop;
  t << equal<expect, size_t>( s->count, 2ul ) << FAS_FL;
}

UNIT(pool_reuse_and_limit, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  pool<empty_mutex> buffers(4, 1);
  t << is_true<expect>( buffers.empty() ) << FAS_FL;

  data_ptr fresh = buffers.create();
  t << is_true<assert>( fresh != nullptr ) << FAS_FL;
  t << stop;
  t << is_true<expect>( fresh->capacity() >= 4ul ) << FAS_FL;

  data_ptr oversized(new data_type());
  oversized->reserve(64);
  t << is_true<expect>( buffers.free(nullptr) == nullptr ) << FAS_FL;
  t << is_true<expect>( buffers.free(std::move(oversized)) == nullptr ) << FAS_FL;
  t << is_true<expect>( buffers.filled() ) << FAS_FL;

  data_ptr reused = buffers.create();
  t << is_true<assert>( reused != nullptr ) << FAS_FL;
  t << stop;
  t << is_true<expect>( buffers.empty() ) << FAS_FL;

  data_ptr extra(new data_type());
  extra->reserve(8);
  data_ptr rejected = buffers.free(std::move(reused));
  t << is_true<expect>( rejected == nullptr ) << FAS_FL;
  rejected = buffers.free(std::move(extra));
  t << is_true<expect>( rejected != nullptr ) << FAS_FL;
  t << nothing;
}

UNIT(registry_pushers, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  registry_options opt;
  opt.resolution = resolutions::none;
  opt.aggregation_step_ts = 10;
  aggregator_registry reg(opt);

  reduced_data rd;
  rd.ts = 0;
  rd.count = 1;
  rd.data = {1};
  t << is_false<expect>( reg.add("", rd) ) << FAS_FL;
  t << is_true<expect>( reg.pop(bad_id) == nullptr ) << FAS_FL;
  t << is_true<expect>( reg.force_pop(bad_id) == nullptr ) << FAS_FL;
  t << is_true<expect>( reg.get_name(bad_id).empty() ) << FAS_FL;
  t << is_true<expect>( reg.get_aggregator(1000000) == nullptr ) << FAS_FL;

  reg.set_initializer([](const std::string&, reduced_data* data) noexcept
  {
    data->ts = 0;
    data->count = 1;
    data->data = {7};
    return true;
  });
  auto primed = reg.create_aggregator("primed", 0);
  auto primed_data = reg.force_pop(primed);
  t << is_true<assert>( primed_data != nullptr ) << FAS_FL;
  t << stop;
  t << equal<expect>( primed_data->max, 7 ) << FAS_FL;

  reg.enable(false);
  auto disabled = reg.create_aggregator("disabled", 0);
  t << is_true<expect>( reg.force_pop(disabled) == nullptr ) << FAS_FL;
  reg.enable(true);

  auto data_id = reg.create_aggregator("data", 0);
  t << is_true<expect>( reg.create_data_pusher(bad_id, nullptr) == nullptr ) << FAS_FL;
  auto data_pusher = reg.create_data_pusher(data_id, nullptr);
  data_type values = {1, 2, 3};
  data_pusher(0, std::move(values), 3);
  auto named_data_pusher = reg.create_data_pusher("named_data", nullptr, 0);
  data_type named_values = {4};
  named_data_pusher(0, std::move(named_values), 1);

  t << is_true<expect>( reg.create_reduced_pusher(bad_id, nullptr) == nullptr ) << FAS_FL;
  auto reduced_pusher = reg.create_reduced_pusher(data_id, nullptr);
  reduced_pusher(rd);
  auto named_reduced_pusher = reg.create_reduced_pusher("named_reduced", nullptr, 0);
  named_reduced_pusher(rd);

  auto simple_pusher = reg.create_simple_pusher("simple", nullptr, 0);
  t << is_true<assert>( simple_pusher != nullptr ) << FAS_FL;
  t << stop;
  simple_pusher(0, 9, 1);

  t << is_true<expect>( reg.create_composite_pusher(bad_id, bad_id, bad_id, nullptr, nullptr, nullptr, false) == nullptr ) << FAS_FL;
  auto composite = reg.create_composite_pusher("time", "read", "write", nullptr, nullptr, nullptr, true, 0);
  t << is_true<assert>( composite != nullptr ) << FAS_FL;
  t << stop;
  composite(0, 15, 1, 100, 200);

  auto time_data = reg.force_pop(reg.create_aggregator("time", 0));
  t << is_true<assert>( time_data != nullptr ) << FAS_FL;
  t << stop;
  t << equal<expect>( time_data->max, 15 ) << FAS_FL;
  t << nothing;
}

UNIT(registry_pool_stress, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  ::wrtstat::wrtstat::options_type opt;
  opt.resolution = resolutions::none;
  opt.aggregation_step_ts = 10;
  opt.reducer_limit = 16;
  opt.reducer_levels = 8;
  opt.pool_size = 4;
  std::atomic<size_t> handled(0);
  opt.handler = [&handled](const std::string&, aggregated_data::ptr) noexcept { ++handled; };
  ::wrtstat::wrtstat stat(opt);

  const int threads_count = 4;
  const int values_count = 20000;
  std::vector<std::thread> threads;
  for (int th = 0; th < threads_count; ++th)
  {
    threads.emplace_back([&stat, th]()
    {
      auto meter = stat.create_value_meter("metric" + std::to_string(th));
      for (int i = 0; i < values_count; ++i)
        meter.create(i, 1).push(i/100);
    });
  }
  threads.emplace_back([&stat]()
  {
    for (int i = 0; i < 100; ++i)
    {
      stat.enable(i%2==0);
      stat.pushout();
    }
    stat.enable(true);
  });
  for (auto& th : threads)
    th.join();
  stat.force_pushout();
  t << is_true<expect>( handled > 0 ) << FAS_FL;
}

UNIT(destructor_drains_closed_windows, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  size_t handled = 0;
  {
    ::wrtstat::wrtstat_options opt;
    opt.resolution = resolutions::none;
    opt.aggregation_step_ts = 10;
    opt.handler = [&handled](const std::string&, aggregated_data::ptr) noexcept { ++handled; };
    ::wrtstat::wrtstat stat(opt);
    ::wrtstat::id_t id = stat.create_aggregator("m", 0);
    // add не использует обработчик: окна 0 и 10 закрыты и ждут в очереди, окно 20 накапливается
    stat.add(id, 0, 1, 1);
    stat.add(id, 10, 2, 1);
    stat.add(id, 20, 3, 1);
  }
  t << equal<expect, size_t>( handled, 3ul ) << FAS_FL;
}

UNIT(force_pushout_returns_queue_first, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  ::wrtstat::wrtstat_options opt;
  opt.resolution = resolutions::none;
  opt.aggregation_step_ts = 10;
  ::wrtstat::wrtstat stat(opt);
  ::wrtstat::id_t id = stat.create_aggregator("m", 0);
  stat.add(id, 0, 1, 1);
  stat.add(id, 10, 2, 1);
  stat.add(id, 20, 3, 1);
  t << equal<expect, size_t>( stat.force_pushout(), 1ul ) << FAS_FL;
  t << equal<expect, size_t>( stat.force_pushout(), 1ul ) << FAS_FL;
  t << equal<expect, size_t>( stat.force_pushout(), 1ul ) << FAS_FL;
  t << equal<expect, size_t>( stat.force_pushout(), 0ul ) << FAS_FL;
}

UNIT(multi_aggregator_push_percentiles, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  multi_aggregator_options opt;
  opt.resolution = resolutions::none;
  opt.aggregation_step_ts = 10;
  opt.hash_size = 4;
  multi_aggregator ma(opt);

  reduced_data rd;
  rd.ts = 0;
  rd.count = 4;
  rd.min = 1;
  rd.max = 4;
  rd.avg = 2;
  rd.data = {1, 2, 3, 4};

  size_t calls = 0;
  value_type perc100 = 0;
  auto handler = [&calls, &perc100](request::push::ptr p) noexcept
  {
    ++calls;
    perc100 = p->perc100;
  };
  ma.push("m", rd, handler);
  rd.ts = 10;
  ma.push("m", rd, handler);
  t << equal<expect, size_t>( calls, 1ul ) << FAS_FL;
  t << equal<expect, value_type>( perc100, 4 ) << FAS_FL;
}

namespace {

// Закрывает окно из значений in и возвращает его после урезания на выходе
wrtstat::aggregator::aggregated_ptr trimmed_window(
  wrtstat::reducer_options::mode m, size_t limit, size_t levels, size_t outgoing,
  const std::vector<wrtstat::value_type>& in)
{
  using namespace wrtstat;
  aggregator_options opt;
  opt.reducer_limit = limit;
  opt.reducer_levels = levels;
  opt.reducer_mode = m;
  opt.initial_mode = m;
  opt.resolution = resolutions::none;
  opt.aggregation_step_ts = 1000000;
  opt.outgoing_reduced_size = outgoing;

  aggregator ag(0, opt);
  for ( auto v : in )
    ag.add( 0, v, 1 );
  return ag.force_pop();
}

}

// Урезание на выходе выбирает по рангам: периодические данные не искажаются,
// даже если окно уместилось в один уровень и режим nth (данные в порядке прихода)
UNIT(trimming_periodic_single_level, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  std::vector<value_type> in;
  for ( size_t i = 0; i < 1024; ++i )
    in.push_back( static_cast<value_type>( (i % 4) * 100 ) );

  for ( auto m : { reducer_options::mode::sorting, reducer_options::mode::nth } )
  {
    auto s = trimmed_window( m, 4096, 256, 128, in );
    t << is_true<assert>( s != nullptr ) << FAS_FL;
    t << stop;

    t << equal<expect, size_t>( s->data.size(), 128ul ) << FAS_FL;
    size_t counts[4] = {0, 0, 0, 0};
    for ( auto v : s->data )
      ++counts[ static_cast<size_t>(v) / 100 ];
    for ( size_t c : counts )
      t << equal<expect, size_t>( c, 32ul ) << FAS_FL;
  }
}

// Размер результата равен outgoing_reduced_size при любом соотношении размеров
UNIT(trimming_exact_size, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  struct config { size_t count, outgoing; };
  const config configs[] = { {10, 9}, {10, 5}, {10, 1}, {100, 99}, {100, 51}, {1000, 128}, {1000, 700}, {143, 128} };
  for ( const config& c : configs )
  {
    std::vector<value_type> in;
    for ( size_t i = 0; i < c.count; ++i )
      in.push_back( static_cast<value_type>( (i * 7919) % 1000 ) );
    auto s = trimmed_window( reducer_options::mode::nth, 4096, 256, c.outgoing, in );
    t << is_true<assert>( s != nullptr ) << FAS_FL;
    t << stop;
    t << equal<expect, size_t>( s->data.size(), c.outgoing ) << FAS_FL;
    t << equal<expect, size_t>( s->count, c.count ) << FAS_FL;
  }
}

// Урезание представляет всё окно, а не только его начало: при шаге по позициям,
// равном числу уровней, выборка могла бы состоять из значений одного уровня
// (куска окна по времени)
UNIT(trimming_covers_all_levels, "")
{
  using namespace fas::testing;
  using namespace wrtstat;

  // 8 уровней по 64 значения, значение равно номеру (тренд внутри окна)
  std::vector<value_type> in;
  for ( size_t i = 0; i < 512; ++i )
    in.push_back( static_cast<value_type>( i ) );

  for ( auto m : { reducer_options::mode::sorting, reducer_options::mode::nth } )
  {
    // после сжатия 64 значения, урезание до 8: шаг 8 равен числу уровней
    auto s = trimmed_window( m, 64, 8, 8, in );
    t << is_true<assert>( s != nullptr ) << FAS_FL;
    t << stop;
    t << equal<expect, size_t>( s->data.size(), 8ul ) << FAS_FL;
    value_type mx = *std::max_element( s->data.begin(), s->data.end() );
    // все значения с первого уровня были бы меньше 64
    t << is_true<expect>( mx > 400 ) << FAS_FL;
  }
}

}

BEGIN_SUITE(regression, "")
  ADD_UNIT(zero_step_options)
  ADD_UNIT(separator_time_jump)
  ADD_UNIT(perc100_is_max)
  ADD_UNIT(pusher_after_clear)
  ADD_UNIT(del_returns_true)
  ADD_UNIT(dict_pos2id)
  ADD_UNIT(packer_data_limit)
  ADD_UNIT(value_point_single_push)
  ADD_UNIT(reentrant_handler)
  ADD_UNIT(pool_reuse_and_limit)
  ADD_UNIT(registry_pushers)
  ADD_UNIT(registry_pool_stress)
  ADD_UNIT(destructor_drains_closed_windows)
  ADD_UNIT(force_pushout_returns_queue_first)
  ADD_UNIT(multi_aggregator_push_percentiles)
  ADD_UNIT(trimming_periodic_single_level)
  ADD_UNIT(trimming_exact_size)
  ADD_UNIT(trimming_covers_all_levels)
END_SUITE(regression)
