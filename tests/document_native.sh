#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
zeal-stage bin/fonttest.bin "$work/rom.img"
{
  echo 'run 20000000'
  for key in F O N T T E S T PERIOD B I N ENTER; do
    echo "tap $key"
    echo 'run 650000'
  done
  echo 'until _doc_test_done 200000000'
  echo 'expect mem _doc_test_result 0'
} | zeal-headless --isolated --rtc-start 946684800 --console --strict --format=jsonl \
    --rom "$work/rom.img" --map bin/fonttest.map
