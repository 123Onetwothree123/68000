#include "BuiltinImage.hpp"
#include <print>
const std::array<std::uint8_t, 12> BuiltinImage::DefaultImage{
    0x70,
    0x00,             // moveq #0,d0
    0x11,
    0xC0,
    0x00,
    0x10,             // move.b d0,$10
    0x10,
    0x38,
    0x00,
    0x10,             // move.b $10,d0
    0x4E,
    0x40,             // trap #0
};
void BuiltinImage::Load(memory &Memory)
{
    // 抄NEMU init_isa()的memcpy(guest_to_host(CONFIG_MBASE), img, sizeof(img))
    for (std::size_t i{0}; i < DefaultImage.size(); ++i)
    {
        Memory.write(static_cast<std::uint32_t>(0x100 + i), DefaultImage[i], InstructionSize::BYTE);
    }
    Memory.write(0x0000, 0x1000, InstructionSize::LONG); // 复位向量：SSP
    Memory.write(0x0004, 0x0100, InstructionSize::LONG); // 复位向量：PC
    Memory.write(0x0080, 0x0020, InstructionSize::LONG); // trap #0 向量指向死循环
    Memory.write(0x20, 0x60, InstructionSize::BYTE);
    Memory.write(0x21, 0xFE, InstructionSize::BYTE);
}
void BuiltinImage::PrintTrapResult(const CentralProcessingUnit &CPU) const
{
    // 对应NEMU的nemu_trap检查：D0 == 0
    if (CPU.GetRegister(D0) == 0)
    {
        std::println("HIT GOOD TRAP");
    }
    else
    {
        std::println("HIT BAD TRAP");
    }
}
