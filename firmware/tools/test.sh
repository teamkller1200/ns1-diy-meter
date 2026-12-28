#!/bin/sh
# 全部のテスト: sh tools/test.sh
set -e
cd "$(dirname "$0")/.."; mkdir -p build
g++ -std=c++17 -Wall -Wextra -O2 -fsanitize=address,undefined core/*.cpp sim/ft81x_raster.cpp test/test_logic.cpp -o build/test_logic
build/test_logic
g++ -std=c++17 -Wall -Wextra -O2 -fsanitize=address,undefined core/*.cpp test/test_meter.cpp -o build/test_meter
build/test_meter 1   # 0-100の誤差
build/test_meter 2   # 距離、保存、スマホとCDIのやり取り
