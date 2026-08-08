#include "atari_io.hpp"

namespace machine::atari
{

// 目标：让 EmuTOS 启动流程通过。除 Blitter（0x8A 页，见文件末尾 RunBlitter）外，
// 寄存器都做成"可写可读、无副作用"，关键状态位给合理默认值。
std::uint8_t AtariIo::Read(std::uint32_t address)
{
    switch ((address & 0xFF00) >> 8)
    {
    case 0x80: // GST/MMU：内存配置
    case 0x82: // Shifter 视频
    case 0x86: // DMA
    case 0x88: // PSG YM2149
    case 0xFA: // MFP 68901：寄存器阵回读
    {
        const auto Idx{static_cast<std::uint8_t>(address & 0xFF)};
        if ((address & 0xFF00) == 0x8200 && Idx == 0x60)
        {
            // 0xFF8260 = Shifter 视频模式寄存器（锁存 EmuTOS 的写入）
            return ShifterMode;
        }
        if (Idx < 0x32)
        {
            if (Idx == 0x01)
            {
                // GPIP：低电平有效输入，空闲 = 0xFF；bit0=IKBD ACIA 中断，bit4=MIDI 中断
                std::uint8_t gpip{0x7F};
                if (IkbdRxPending)
                {
                    gpip &= static_cast<std::uint8_t>(~0x01);
                }
                return gpip;
            }
            return MfpRegs[Idx];
        }
        return 0;
    }
    case 0x8A: // Blitter：寄存器阵回读
    {
        const auto Idx{static_cast<std::uint8_t>(address & 0x3F)};
        if (Idx == 0x3C)
        {
            return static_cast<std::uint8_t>(BlitRegs[Idx] & 0x7F); // 瞬时 blit：BUSY 恒已清零
        }
        return BlitRegs[Idx];
    }
    case 0xFC: // IKBD/ACIA 键盘：0xFFFFFC00=状态/控制 0xFFFFFC02=数据
    {
        const auto Low{static_cast<std::uint8_t>(address & 0xFF)};
        if ((Low & 0x07) == 0 || (Low & 0x07) == 1)
        {
            // 6850 ACIA 状态：bit0=RDRF（接收有数据）bit1=TDRE（发送空，恒1）
            // bit7=IRQ（有数据且接收中断使能时置位）
            auto status{static_cast<std::uint8_t>((IkbdRxPending ? 0x01 : 0x00) | 0x02)};
            if (IkbdRxPending && (AciaControl & 0x80))
            {
                status |= 0x80;
            }
            return status;
        }
        if ((Low & 0x07) == 2 || (Low & 0x07) == 3)
        {
            if (IkbdRxCount > 0)
            {
                const auto B{IkbdRxQueue[0]};
                for (int I{0}; I < IkbdRxCount - 1; ++I)
                {
                    IkbdRxQueue[I] = IkbdRxQueue[I + 1];
                }
                --IkbdRxCount;
                IkbdRxPending = IkbdRxCount > 0;
                if (!IkbdRxPending)
                {
                    AciaIrqPending = false; // 队列读完 = 应答中断
                }
                return B;
            }
            return 0;
        }
        return 0;
    }
    default:
        return 0;
    }
}
void AtariIo::Write(std::uint32_t address, std::uint8_t value)
{
    if ((address & 0xFF00) == 0x8200 && (address & 0xFF) == 0x60)
    {
        ShifterMode = value & 0x07; // 锁存 Shifter 视频模式（0=低 16色，1=中 4色，2=高 mono）
        return;
    }
    if (((address & 0xFF00) >> 8) == 0x8A)
    {
        const auto Idx{static_cast<std::uint8_t>(address & 0x3F)};
        BlitRegs[Idx] = value;
        if (Idx == 0x3C && (value & 0x80) && BlitReg16(0x38) != 0)
        {
            // 写状态寄存器 BUSY=1 启动 blit（y_count=0 说明是轮询循环里 tas 的多余重写，忽略）
            RunBlitter();
        }
        return;
    }
    if (((address & 0xFF00) >> 8) == 0xFA)
    {
        const auto Idx{static_cast<std::uint8_t>(address & 0xFF)};
        if (Idx < 0x32)
        {
            MfpRegs[Idx] = value; // 锁存写（read-modify-write 需要回读）
            if (Idx == 0x1D)
            {
                MfpTimerCEnabled = (value & 0xF0) != 0; // TCDCR：高4位为 Timer C 控制（0x50 = /64 分频启动）
            }
        }
        return; // MFP 其余寄存器：忽略
    }
    if (((address & 0xFF00) >> 8) != 0xFC)
    {
        return; // 其余外设寄存器写：忽略
    }
    const auto Low{static_cast<std::uint8_t>(address & 0xFF)};
    if ((Low & 0x07) == 0 || (Low & 0x07) == 1)
    {
        if (value == 0x03)
        {
            IkbdRxPending = false;
            AciaIrqPending = false; // ACIA 主复位
            AciaControl = 0;
        }
        else
        {
            AciaControl = value; // 控制寄存器（bit7 = 接收中断使能）
        }
        return;
    }
    if ((Low & 0x07) == 2 || (Low & 0x07) == 3)
    {
        // 键盘命令响应（EmuTOS 分发：>=0xF6 为响应包，0xF5 走按键路径被丢弃）：
        // 0x80=复位 → 版本字节 0xF1；0x1C=读时钟 → 0xFC + 6 字节时间（0xFC 触发 clockvec 完成命令）；
        // 其他命令 → ACK 0xF5（无副作用）
        IkbdRxCount = 0;
        if (value == 0x80)
        {
            IkbdRxQueue[IkbdRxCount++] = 0xF1;
        }
        else if (value == 0x1C)
        {
            IkbdRxQueue[IkbdRxCount++] = 0xFC;
            for (int I{0}; I < 6; ++I)
            {
                IkbdRxQueue[IkbdRxCount++] = 0x00; // 时间：时 分 秒 日 月 年 = 0（未设置）
            }
        }
        else
        {
            IkbdRxQueue[IkbdRxCount++] = 0xF5;
        }
        IkbdRxPending = true;
        AciaIrqPending = true; // ACIA 接收就绪 → MFP 中断
    }
}
bool AtariIo::IsMfpTimerCEnabled() const
{
    return MfpTimerCEnabled;
}
bool AtariIo::IsAciaIrqPending() const
{
    return AciaIrqPending;
}
std::uint8_t AtariIo::ReadAciaControl() const
{
    return AciaControl;
}
void AtariIo::InjectIkbdByte(std::uint8_t data)
{
    if (IkbdRxCount >= static_cast<int>(sizeof(IkbdRxQueue)))
    {
        return;
    }
    IkbdRxQueue[IkbdRxCount++] = data;
    IkbdRxPending = true;
    AciaIrqPending = true; // 注入字节 → ACIA 接收中断
}

// ===== Blitter（瞬时模型）=====
// 算法按 EmuTOS vdi_raster.c 的 do_blit()（与真实硬件一致）：
// 每行 x_count 个字，源经 32 位移位缓冲按 skew 右移，FXSR=行首多取一次，
// NFSR=行尾少取一次；目的按 OP 组合后经 endmask 合并写回；
// 行末 src/dst 地址加 Y 增量，halftone 行号随 dst_y_inc 方向 ±1（mod 16）。
std::uint16_t AtariIo::BlitReg16(int index) const
{
    return static_cast<std::uint16_t>((BlitRegs[index] << 8) | BlitRegs[index + 1]);
}
std::uint32_t AtariIo::BlitReg24(int index) const
{
    return (static_cast<std::uint32_t>(BlitRegs[index + 1]) << 16) | (static_cast<std::uint32_t>(BlitRegs[index + 2]) << 8) | static_cast<std::uint32_t>(BlitRegs[index + 3]);
}
std::uint16_t AtariIo::BlitReadWord(std::uint32_t address) const
{
    address &= 0xFFFFFE; // 24 位、字对齐
    return static_cast<std::uint16_t>((Mem.ReadPhysical(address) << 8) | Mem.ReadPhysical(address + 1));
}
void AtariIo::BlitWriteWord(std::uint32_t address, std::uint16_t value)
{
    address &= 0xFFFFFE;
    Mem.WritePhysical(address, static_cast<std::uint8_t>(value >> 8));
    Mem.WritePhysical(address + 1, static_cast<std::uint8_t>(value));
}
void AtariIo::RunBlitter()
{
    const auto SrcXInc{static_cast<std::int16_t>(BlitReg16(0x20))};
    const auto SrcYInc{static_cast<std::int16_t>(BlitReg16(0x22))};
    std::uint32_t SrcAddr{BlitReg24(0x24)};
    const auto Endmask1{BlitReg16(0x28)};
    const auto Endmask2{BlitReg16(0x2A)};
    const auto Endmask3{BlitReg16(0x2C)};
    const auto DstXInc{static_cast<std::int16_t>(BlitReg16(0x2E))};
    const auto DstYInc{static_cast<std::int16_t>(BlitReg16(0x30))};
    std::uint32_t DstAddr{BlitReg24(0x32)};
    std::uint32_t YCount{BlitReg16(0x38)};
    const std::uint32_t XCount{BlitReg16(0x36)};
    const auto Hop{static_cast<std::uint8_t>(BlitRegs[0x3A] & 0x03)};
    const auto Op{static_cast<std::uint8_t>(BlitRegs[0x3B] & 0x0F)};
    const auto Skew{BlitRegs[0x3D]};
    auto LineNo{static_cast<std::uint8_t>(BlitRegs[0x3C] & 0x0F)}; // 起始 halftone 行号
    if (XCount == 0)
    {
        return; // x_count=0 硬件上当 65536，EmuTOS 不会这么用，直接忽略防失控
    }
    do
    {
        std::uint32_t xc{XCount};
        bool first{true};
        std::uint32_t SrcIn{0}; // 32 位源移位缓冲
        do
        {
            const bool last{xc == 1};
            if (SrcXInc >= 0)
            {
                if (first && (Skew & 0x80)) // FXSR：行首额外取一个源字
                {
                    SrcIn = BlitReadWord(SrcAddr);
                    SrcAddr += SrcXInc;
                }
                SrcIn <<= 16;
                if (last && (Skew & 0x40)) // NFSR：行尾不取源
                {
                    SrcAddr -= SrcXInc;
                }
                else
                {
                    SrcIn |= BlitReadWord(SrcAddr);
                    if (!last)
                    {
                        SrcAddr += SrcXInc;
                    }
                }
            }
            else
            {
                if (first && (Skew & 0x80))
                {
                    SrcIn = BlitReadWord(SrcAddr);
                    SrcAddr += SrcXInc;
                }
                else
                {
                    SrcIn >>= 16;
                }
                if (last && (Skew & 0x40))
                {
                    SrcAddr -= SrcXInc;
                }
                else
                {
                    SrcIn |= static_cast<std::uint32_t>(BlitReadWord(SrcAddr)) << 16;
                    if (!last)
                    {
                        SrcAddr += SrcXInc;
                    }
                }
            }
            const auto SrcOut{static_cast<std::uint16_t>(SrcIn >> (Skew & 0x0F))};
            // halftone RAM 在 blitter 内部是字节交换的
            const auto Halftone{static_cast<std::uint16_t>((BlitRegs[LineNo * 2 + 1] << 8) | BlitRegs[LineNo * 2])};
            std::uint16_t Src;
            switch (Hop)
            {
            case 0: Src = 0xFFFF; break;              // 全 1
            case 1: Src = Halftone; break;            // 仅 halftone
            case 2: Src = SrcOut; break;              // 仅源
            default: Src = SrcOut & Halftone; break;  // 源 AND halftone
            }
            const auto DstIn{BlitReadWord(DstAddr)};
            std::uint16_t DstOut{0};
            switch (Op) // 4 位真值表：结果位 = Op[(S<<1)|D]
            {
            case 0: DstOut = 0; break;
            case 1: DstOut = Src & DstIn; break;
            case 2: DstOut = Src & ~DstIn; break;
            case 3: DstOut = Src; break;
            case 4: DstOut = ~Src & DstIn; break;
            case 5: DstOut = DstIn; break;
            case 6: DstOut = Src ^ DstIn; break;
            case 7: DstOut = Src | DstIn; break;
            case 8: DstOut = ~Src & ~DstIn; break;
            case 9: DstOut = ~Src ^ DstIn; break;
            case 10: DstOut = ~DstIn; break;
            case 11: DstOut = Src | ~DstIn; break;
            case 12: DstOut = ~Src; break;
            case 13: DstOut = ~Src | DstIn; break;
            case 14: DstOut = ~Src | ~DstIn; break;
            case 15: DstOut = 0xFFFF; break;
            }
            std::uint16_t Mask;
            if (first)
            {
                Mask = last ? (Endmask1 & Endmask3) : Endmask1; // 单字行：首尾掩码相与
            }
            else
            {
                Mask = last ? Endmask3 : Endmask2;
            }
            BlitWriteWord(DstAddr, static_cast<std::uint16_t>((DstOut & Mask) | (DstIn & ~Mask)));
            if (!last)
            {
                DstAddr += DstXInc;
            }
            first = false;
        } while (--xc != 0);
        LineNo = static_cast<std::uint8_t>((LineNo + (DstYInc >= 0 ? 1 : 15)) & 0x0F);
        SrcAddr += SrcYInc;
        DstAddr += DstYInc;
    } while (--YCount != 0);
    BlitRegs[0x38] = 0; // y_count 归 0 = blit 完成
    BlitRegs[0x39] = 0;
    BlitRegs[0x3C] &= 0x7F;
}

} // namespace machine::atari
