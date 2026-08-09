#!/bin/bash
# 全量运行 Tom Harte 68000 单步测试，输出每指令 pass/fail 统计。
# 用法: run_all.sh [并发数] [指令名过滤子串]
DIR=/tmp/harte68k/680x0/68000/v1
BIN="$(dirname "$0")/singlestep"
P="${1:-$(nproc)}"
FILTER="$2"
ls "$DIR"/*.json.gz | grep "$FILTER" | xargs -P "$P" -I{} sh -c '"$0" "{}" 0 | tail -1' "$BIN" | sort
