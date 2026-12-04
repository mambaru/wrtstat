#!/bin/bash

# Копия external/cmake-ci/scripts/coverage-report.sh с одним отличием:
# lcov 2.x с GCC 14 сообщает "mismatched end line" для функций из макроса UNIT
# (end line расходится между инстансами шаблонов). Счетчики строк при этом корректны,
# поэтому такая ошибка игнорируется. Сабмодуль cmake-ci не меняется.
#
# Запускать из корня проекта:
# ./scripts/coverage-report.sh [build_dir] [report_dir|summary|no-report]

prjdir="${PWD}"
project_name="$(basename ${PWD})"

if [ -z "$1" ]; then
  build_dir="${prjdir}/build"
else
  build_dir="${prjdir}/$1"
fi

if [ -z "$2" ]; then
  cov_report=$build_dir/cov-report
else
  cov_report="$2"
fi

if [ ! -d "$build_dir" ]; then
  echo "You need to build ($build_dir) a project with the option -DCODE_COVERAGE=ON and run tests"
  exit 1
fi

gcda_count="$(find ./ -type f -iname '*.gcda' | wc -l)"

if [ "$gcda_count" = "0" ]; then
  echo "Not found * .gcda files"
  echo "You need to build a project with the option -DCODE_COVERAGE=ON and run tests"
  exit 1
fi

IGNORE="--ignore-errors inconsistent"
cov_info=$build_dir/$project_name-coverage.info

rm -f $cov_info

echo "We collect data for the report..."
lcov --quiet --capture --directory "$build_dir" --base-directory $prjdir --no-external $IGNORE --output-file $cov_info || exit 1

echo "Delete data for submodules..."
lcov --quiet --remove $cov_info '*/external/*' $IGNORE --output-file $cov_info || exit 2

if [ "$cov_report" != "no-report" ]; then
  lcov --summary $cov_info $IGNORE
  if [ "$cov_report" != "summary" ]; then
    rm -rf $cov_report
    echo "Create html report..."
    mkdir -p $cov_report
    genhtml --quiet $IGNORE -o $cov_report $cov_info || exit 3
    echo "To view the report run:"
    echo -e "\tgoogle-chrome $cov_report/index.html"
  fi
fi
