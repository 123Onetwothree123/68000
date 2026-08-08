#ifndef UART_HPP
#define UART_HPP
#include <cstdint>
#include <deque>
#include "../../memory.hpp"

// 内存映射 UART：状态寄存器 0xF10000 / 数据寄存器 0xF10001。
// 由整机装配者（main）通过 MapIo 挂到总线上。
class uart : public BusDevice
{
private:
    static constexpr std::uint32_t StatusAddress = 0xF10000; // 读: bit7=发送就绪(恒1) bit0=接收有数据
    static constexpr std::uint32_t DataAddress = 0xF10001;   // 读: 取字符 写: 输出字符
    std::deque<std::uint8_t> RxQueue;
    bool RxEof{false};

    // 非阻塞地把 stdin 里已到达的字节搬进 RxQueue
    void PollStdin();

public:
    uart() = default;
    ~uart() override = default;
    static constexpr std::uint32_t BaseAddress = StatusAddress; // MapIo 起点（占 2 字节）
    std::uint8_t Read(std::uint32_t address) override;
    void Write(std::uint32_t address, std::uint8_t value) override;
    // 把 stdin 切到非规范无回显模式（管道/重定向时自动跳过），退出或收到信号时恢复
    static void SetupStdin();
};
#endif
