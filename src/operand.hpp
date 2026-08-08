#ifndef OPERAND_HPP
#define OPERAND_HPP
#include "kind.hpp"
#include <cstdint>
class operand
{
private:
    kind KIND;
    std::uint32_t value;
    std::uint8_t reg;

public:
    operand() = default;
    ~operand() = default;
    kind GetKind() const;
    std::uint32_t GetValue() const;
    std::uint8_t GetRegister() const;
    operand(kind InputKind, std::uint32_t InputValue, std::uint8_t InputRegister);
};
#endif