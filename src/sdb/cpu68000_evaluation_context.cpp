#include <format>
#include "cpu68000_evaluation_context.hpp"
#include "expressions/ExpressionError.hpp"

CPU68000EvaluationContext::CPU68000EvaluationContext(CentralProcessingUnit &InputCPU, memory &InputMemory)
    : CPU{InputCPU}, Memory{InputMemory}
{
}
std::uint32_t CPU68000EvaluationContext::ReadRegister(std::string_view name) const
{
    const auto ParseDn{[&](std::string_view n) -> std::optional<std::size_t>
                       {
                           if (n.size() == 2 && (n[0] == 'd' || n[0] == 'D') && n[1] >= '0' && n[1] <= '7')
                           {
                               return static_cast<std::size_t>(n[1] - '0');
                           }
                           return std::nullopt;
                       }};
    const auto ParseAn{[&](std::string_view n) -> std::optional<std::size_t>
                       {
                           if (n.size() == 2 && (n[0] == 'a' || n[0] == 'A') && n[1] >= '0' && n[1] <= '7')
                           {
                               return static_cast<std::size_t>(n[1] - '0' + 8);
                           }
                           return std::nullopt;
                       }};
    if (auto Dn = ParseDn(name))
    {
        return CPU.GetRegister(*Dn);
    }
    if (auto An = ParseAn(name))
    {
        return CPU.GetRegister(*An);
    }
    if (name == "$pc" || name == "pc")
    {
        return CPU.GetRegisterPC();
    }
    if (name == "$sr" || name == "sr")
    {
        return CPU.GetSR();
    }
    if (name == "$usp" || name == "usp")
    {
        return CPU.GetRegister(USP);
    }
    if (name == "$ssp" || name == "ssp")
    {
        return CPU.GetRegister(SSP);
    }
    if (name == "$sp" || name == "sp")
    {
        return CPU.GetRegister(SSP); // 监督模式下的当前栈指针
    }
    throw ExpressionError(std::format("{}是无效的寄存器名字", std::string(name)));
}
std::uint32_t CPU68000EvaluationContext::ReadMemory(std::uint32_t address) const
{
    return Memory.read(address, InstructionSize::BYTE);
}
std::uint32_t CPU68000EvaluationContext::GetPC() const
{
    return CPU.GetRegisterPC();
}
