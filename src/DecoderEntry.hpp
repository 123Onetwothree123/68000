#ifndef DECODERENTRY_HPP
#define DECODERENTRY_HPP
#include <cstdint>
#include "opcode.hpp"
#include "mode.hpp"
#include "InstructionSize.hpp"

struct DecoderEntry
{
    std::uint16_t mask;    // 模式匹配掩码，保留要比较的位
    std::uint16_t match;   // 目标值，(word & mask) == match 即命中
    opcode OP;             // 命中的指令
    mode MODE;             // mode::UNKNOWN 表示从 word 的 bits 5-3 提取寻址模式
    InstructionSize SIZE;  // 操作数大小（.B/.W/.L）
    std::uint8_t reg_pos;  // 寄存器字段位置：0 = bits 2-0，9 = bits 11-9，255 = 无寄存器
    std::uint8_t words;    // 指令字数，0 = 按 MODE/SIZE 自动计算
    std::uint8_t cycles;   // 68000 名义周期数
};
#endif
