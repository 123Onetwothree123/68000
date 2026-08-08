#ifndef MACHINE_MACHINE_HPP
#define MACHINE_MACHINE_HPP

#include <cstdint>

class CentralProcessingUnit;

namespace machine
{

// 一次待服务中断的描述：异常向量号 + 优先级（CPU 用它提升 IPL）
struct IrqRequest
{
    std::uint8_t Vector;
    std::uint8_t Level;
};

// 整机接口：把"机器"（芯片组、定时器、中断策略）从 CPU 核心里解耦出来。
// CPU 每条指令调用 Tick 一次、在指令边界调用 PollInterrupt 一次；
// 裸机场景不挂 Machine（nullptr）即为纯 CPU + 内存。
class Machine
{
public:
    virtual ~Machine() = default;
    virtual void Tick(CentralProcessingUnit &Cpu) = 0;
    virtual bool PollInterrupt(CentralProcessingUnit &Cpu, IrqRequest &Irq) = 0;
};

} // namespace machine

#endif
