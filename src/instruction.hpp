#ifndef INSTRUCTION_HPP
#define INSTRUCTION_HPP
#include "opcode.hpp"
#include "mode.hpp"
#include "InstructionSize.hpp"
#include <cstdint>

class instruction
{
private:
    opcode OP;
    mode MODE;
    InstructionSize SIZE;
    std::uint8_t REG;
    std::uint8_t words;
    std::uint8_t cycles;
    std::uint16_t word;

public:
    instruction() = default;
    ~instruction() = default;
    opcode GetOpcode() const;
    mode GetMode() const;
    InstructionSize GetSize() const;
    std::uint8_t GetRegister() const;
    std::uint8_t GetWords() const;
    std::uint8_t GetCycles() const;
    std::uint16_t GetWord() const;
    instruction(opcode InputOpcode, mode InputMode, InstructionSize InputSize, std::uint8_t InputRegister, std::uint8_t InputWords, std::uint8_t InputCycles, std::uint16_t InputWord);
};
#endif
