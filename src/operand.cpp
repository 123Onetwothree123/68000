#include "operand.hpp"
kind operand::GetKind() const
{
    return KIND;
}
std::uint32_t operand::GetValue() const
{
    return value;
}
std::uint8_t operand::GetRegister() const
{
    return reg;
}
operand::operand(kind InputKind, std::uint32_t InputValue, std::uint8_t InputRegister)
{
    KIND = InputKind;
    this->value = InputValue;
    this->reg = InputRegister;
}
