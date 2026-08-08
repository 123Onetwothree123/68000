#include "instruction.hpp"
opcode instruction::GetOpcode() const
{
    return OP;
}
mode instruction::GetMode() const
{
    return MODE;
}
InstructionSize instruction::GetSize() const
{
    return SIZE;
}
std::uint8_t instruction::GetRegister() const
{
    return REG;
}
std::uint8_t instruction::GetWords() const
{
    return words;
}
std::uint8_t instruction::GetCycles() const
{
    return cycles;
}
std::uint16_t instruction::GetWord() const
{
    return word;
}
instruction::instruction(opcode InputOpcode, mode InputMode, InstructionSize InputSize, std::uint8_t InputRegister, std::uint8_t InputWords, std::uint8_t InputCycles, std::uint16_t InputWord)
{
    OP = InputOpcode;
    MODE = InputMode;
    SIZE = InputSize;
    this->REG = InputRegister;
    this->words = InputWords;
    this->cycles = InputCycles;
    this->word = InputWord;
}
