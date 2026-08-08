#ifndef INSN_COUNTER_HPP
#define INSN_COUNTER_HPP
#include <cstdint>
#include "../memory.hpp"

class CentralProcessingUnit;

// 只读指令计数器：8 字节大端，值 = CPU 已执行的指令数（停机/STOP 等待时不计）
class insn_counter : public BusDevice
{
private:
    const CentralProcessingUnit &Cpu;

public:
    static constexpr std::uint32_t BaseAddress = 0xF20000; // MapIo 起点（占 8 字节）
    explicit insn_counter(const CentralProcessingUnit &Cpu) : Cpu(Cpu) {}
    ~insn_counter() override = default;
    std::uint8_t Read(std::uint32_t address) override;
    void Write(std::uint32_t, std::uint8_t) override {} // 只读
};
#endif
