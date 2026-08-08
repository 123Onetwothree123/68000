#include "insn_counter.hpp"
#include "../CentralProcessingUnit.hpp"

std::uint8_t insn_counter::Read(std::uint32_t address)
{
    const auto Shift{(7 - (address - BaseAddress)) * 8};
    return static_cast<std::uint8_t>(Cpu.GetInsnCount() >> Shift);
}
