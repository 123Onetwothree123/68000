#ifndef MACHINE_ATARI_ATARI_IO_HPP
#define MACHINE_ATARI_ATARI_IO_HPP

#include <array>
#include <cstdint>
#include "../../memory.hpp"

namespace machine::atari
{

// Atari ST 芯片组：MFP 68901 + IKBD/ACIA 键盘 + Shifter 视频 + Blitter。
// 挂在两条总线区间：0xFF8000-0xFFFFFF（主硬件区）和 0x8A00-0x8A3F（Blitter 低端镜像）。
// ST 地址解码只看低 8 位地址线（外设选择），高地址线被忽略（镜像）。
class AtariIo : public BusDevice
{
private:
    memory &Mem; // Blitter DMA 用（走物理访问，避免递归进 IO 分发）

    // IKBD ACIA（0xFFFFFC00-0xFFFFFC07）最小模型：收到命令后回复一个字节
    bool IkbdRxPending{false};
    std::uint8_t IkbdRxQueue[64]{0}; // 响应+按键缓冲（一次按键组合最多 4 字节，连发不丢）
    int IkbdRxCount{0};              // 响应队列（0xFC+6 字节时间包等）
    // ACIA 接收就绪 → MFP GPIP0 中断（向量 0x46，level 6）
    bool AciaIrqPending{false};
    std::uint8_t AciaControl{0}; // 6850 控制寄存器锁存（bit7 = RIE 接收中断使能）
    std::uint8_t ShifterMode{0}; // 0xFF8260 Shifter 视频模式锁存（0=低 16色 320x200，1=中 4色 640x200，2=高 mono 640x400）
    // MFP 68901（0xFFFFFA00）：寄存器阵（按物理地址索引 0x01-0x31，仅奇数有效）+ Timer C 使能位
    std::array<std::uint8_t, 0x32> MfpRegs{};
    bool MfpTimerCEnabled{false};
    // Blitter（0xFFFF8A00-0xFFFF8A3F）：按字节锁存 64 字节寄存器阵，
    // 写状态寄存器 BUSY=1 时同步完成整个 blit（瞬时模型）
    std::array<std::uint8_t, 0x40> BlitRegs{};

    void RunBlitter();
    std::uint16_t BlitReg16(int index) const;
    std::uint32_t BlitReg24(int index) const;
    // DMA 读写 RAM：24 位字对齐，越界读 0 / 写忽略
    std::uint16_t BlitReadWord(std::uint32_t address) const;
    void BlitWriteWord(std::uint32_t address, std::uint16_t value);

public:
    explicit AtariIo(memory &Mem) : Mem(Mem) {}
    ~AtariIo() override = default;
    std::uint8_t Read(std::uint32_t address) override;
    void Write(std::uint32_t address, std::uint8_t value) override;
    bool IsMfpTimerCEnabled() const;
    bool IsAciaIrqPending() const;
    std::uint8_t ReadAciaControl() const;
    void InjectIkbdByte(std::uint8_t data); // 注入同时拉起 ACIA 接收中断
};

} // namespace machine::atari

#endif
