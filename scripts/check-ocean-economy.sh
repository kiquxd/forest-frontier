#!/usr/bin/env bash
# Compare the same seed sets after each economic change. Retain all CSVs.
set -euo pipefail
build=${1:?build directory}
base=${2:?baseline prefix}
out=${3:?new prefix}
[[ "$base" != "$out" ]]
"$build/exchange_tests" --shipping-stress | grep -E '^Seed|Broker|Upgraded ports'
status=0
for scenario in paired holdout stress road industry; do
  case "$scenario" in
    road) "$build/freight_tests" --market-stress ;;
    industry) "$build/auction_probe" campaign ;;
    *) "$build/strategy_tests" "--balance-$scenario" ;;
  esac > "$out-$scenario.csv"
  cmp "$base-$scenario.csv" "$out-$scenario.csv" || status=1
done
exit "$status"
