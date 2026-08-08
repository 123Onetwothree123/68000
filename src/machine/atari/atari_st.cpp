#include "atari_st.hpp"
#include "../../CentralProcessingUnit.hpp"
#include <generated/autoconf.h>

namespace machine::atari
{

AtariSt::AtariSt(memory &Mem) : Mem(Mem), Io(Mem)
{
    Mem.MapIo(0xFF8000, 0xFF008000, Io);  // Atari ST 硬件寄存器区（0xFF8000-0xFFFFFFFF，含 0xFFFFxxxx 高端镜像）
    Mem.MapIo(0x8A00, 0x40, Io);          // Blitter 寄存器低端镜像（0x8A00-0x8A3F → 0xFF8A00-0xFF8A3F）
    Mem.AddRomRegion(0xE00000, 0x40000);  // TOS ROM 256K：只读
}
void AtariSt::Tick(CentralProcessingUnit &)
{
    if (IrqInterval > 0)
    {
        IrqCounter++;
        if (IrqCounter >= IrqInterval)
        {
            IrqCounter = 0;
            IrqLine = true;
        }
    }
    if (MfpInterval > 0)
    {
        MfpCounter++;
        if (MfpCounter >= MfpInterval)
        {
            MfpCounter = 0;
            MfpIrqLine = true;
        }
    }
    if (InjectInterval > 0)
    {
        InjectCounter++;
        if (InjectCounter >= InjectInterval)
        {
            InjectCounter = 0;
            // 等键盘处理（[0x118]）装好且 ACIA 接收中断使能后再注入 Enter 键扫描码（0x1C/0x9C）
            if (Mem.read(0x118, InstructionSize::LONG) == 0xE00D0E && (Io.ReadAciaControl() & 0x80))
            {
                Io.InjectIkbdByte(0x1C);
                Io.InjectIkbdByte(0x9C);
            }
        }
    }
}
bool AtariSt::PollInterrupt(CentralProcessingUnit &Cpu, IrqRequest &Irq)
{
    const auto Ipl{(Cpu.GetSR() >> 8) & 0x07};
    // IKBD ACIA 接收中断：level 6，向量 0x46（EmuTOS 在 [0x118] 放键盘/MIDI 处理）
    // 仅当客机已使能接收中断（ACIA RIE）且已安装处理向量（_int_acia）时触发
    if (Io.IsAciaIrqPending() && Ipl < 6 &&
        (Io.ReadAciaControl() & 0x80) && Mem.read(0x118, InstructionSize::LONG) == 0xE00D0E)
    {
        Irq = {0x46, 6};
        return true;
    }
    // MFP 68901 Timer C：level 6，向量 0x45（EmuTOS 在 [0x114] 放 200Hz 处理）
    // 仅当向量已正确安装（_int_timerc）时才服务，防止软重启后模式值覆盖向量导致跑飞
    // 电平保持：被屏蔽时不丢弃，主程序 IPL 降低后立即服务
    if (MfpIrqLine && Io.IsMfpTimerCEnabled() && Ipl < 6 &&
        Mem.read(0x114, InstructionSize::LONG) == 0xE0081C)
    {
        MfpIrqLine = false; // 仅服务后撤除
        Irq = {0x45, 6};
        return true;
    }
    // 通用周期定时器（VBL 等）：仅当向量已安装（非 0）时触发。
    // 裸机 RTOS（uC/OS-II 等）把自动向量 (24+IRQ_LEVEL) 指向自己的节拍 ISR，
    // EmuTOS 向量恒为 0xE00772，两者都满足 != 0。
    if (IrqLine && Ipl < IrqLevel &&
        Mem.read((24 + IrqLevel) * 4, InstructionSize::LONG) != 0)
    {
        IrqLine = false; // 仅服务后撤除
        Irq = {static_cast<std::uint8_t>(24 + IrqLevel), IrqLevel};
        return true;
    }
    return false;
}
void AtariSt::SetIrqInterval(std::size_t instructions)
{
    IrqInterval = instructions;
}
void AtariSt::SetIrqLevel(std::uint8_t level)
{
    IrqLevel = level;
}
void AtariSt::SetMfpInterval(std::size_t instructions)
{
    MfpInterval = instructions;
}
void AtariSt::SetKeyInjectInterval(std::size_t instructions)
{
    InjectInterval = instructions;
}

} // namespace machine::atari
