#!/bin/bash
# 编译 Tom Harte 单步测试台（不依赖 cmake，直接编 CPU 核心 + 测试台）
set -e
cd "$(dirname "$0")/../.."
g++ -std=c++23 -O2 -I include -I src \
    test/singlestep/main.cpp \
    src/CentralProcessingUnit.cpp src/memory.cpp src/decoder.cpp src/instruction.cpp src/operand.cpp \
    -lz -o test/singlestep/singlestep
echo "built test/singlestep/singlestep"
