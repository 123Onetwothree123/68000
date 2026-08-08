#ifndef MACHINE_ATARI_ATARI_ST_HPP
#define MACHINE_ATARI_ATARI_ST_HPP

#include <cstddef>
#include <cstdint>
#include "../machine.hpp"
#include "atari_io.hpp"

namespace machine::atari
{

// Atari ST 整机：芯片组 + 中断策略 + 周期定时器 + 键盘注入。
// 构造时把芯片组挂到总线（0xFF8000 主硬件区 + 0x8A00 Blitter 镜像），并标记 ROM 只读区。
class AtariSt : public Machine
{
private:
    memory &Mem;
    AtariIo Io;
    // 周期定时器（VBL 50Hz）：autovector level 可配（Atari ST VBL = 4）
    bool IrqLine{false};
    std::size_t IrqCounter{0};
    std::size_t IrqInterval{0};
    std::uint8_t IrqLevel{CONFIG_IRQ_LEVEL};
    // MFP 68901 Timer C（200Hz 系统时钟）：level 6，向量 0x45（EmuTOS 写 [0x114]）
    bool MfpIrqLine{false};
    std::size_t MfpCounter{0};
    std::size_t MfpInterval{0};
    // 周期按键注入（供输入等待类程序使用）
    std::size_t InjectCounter{0};
    std::size_t InjectInterval{0};

public:
    explicit AtariSt(memory &Mem);
    ~AtariSt() override = default;
    void Tick(CentralProcessingUnit &Cpu) override;
    bool PollInterrupt(CentralProcessingUnit &Cpu, IrqRequest &Irq) override;
    void SetIrqInterval(std::size_t instructions);
    void SetIrqLevel(std::uint8_t level);
    void SetMfpInterval(std::size_t instructions);
    void SetKeyInjectInterval(std::size_t instructions);
    AtariIo &GetIo() { return Io; } // 交互模式注入键盘用
};

} // namespace machine::atari

#endif
