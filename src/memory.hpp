#ifndef MEMORY_HPP
#define MEMORY_HPP
#include <cstdint>
#include <vector>
#include "InstructionSize.hpp"
#include <generated/autoconf.h>

// 总线设备：挂在内存地址区间上的外设/芯片组（UART、Atari IO 等）。
// address 为绝对地址。
class BusDevice
{
public:
    virtual ~BusDevice() = default;
    virtual std::uint8_t Read(std::uint32_t address) = 0;
    virtual void Write(std::uint32_t address, std::uint8_t value) = 0;
};

// 纯总线 + RAM/ROM：不含任何具体外设。外设由整机（machine）通过 MapIo 挂接。
class memory
{
private:
    std::vector<std::uint8_t> data; // 16MB 太大，堆分配
    struct IoRegion
    {
        std::uint32_t Base;
        std::uint64_t End; // 开区间（uint64 防止 base+size 溢出 32 位）
        BusDevice *Device;
    };
    struct RomRegion
    {
        std::uint32_t Base;
        std::uint32_t End;
    };
    std::vector<IoRegion> IoRegions;   // 数量很少（个位数），线性扫描
    std::vector<RomRegion> RomRegions;

    std::uint8_t ReadByte(std::uint32_t address) const;
    void WriteByte(std::uint32_t address, std::uint8_t value);
    bool IsRom(std::uint32_t address) const;

public:
    memory() { data.resize(CONFIG_MEMORY_SIZE); }
    ~memory() = default;
    std::uint32_t read(std::uint32_t address, InstructionSize size) const;        // 读1/2/4字节，大端
    void write(std::uint32_t address, std::uint32_t value, InstructionSize size); // 写1/2/4字节，大端
    void write(const std::vector<std::uint8_t> &image, std::uint32_t base);       // 镜像装载：物理写，绕过 IO/ROM 保护
    std::size_t size() const;

    void MapIo(std::uint32_t base, std::uint32_t size, BusDevice &device);
    void AddRomRegion(std::uint32_t base, std::uint32_t size);

    // 物理访问：绕过 IO 设备分发，供 DMA（如 Blitter）使用；越界读 0 / 写忽略，ROM 写忽略
    std::uint8_t ReadPhysical(std::uint32_t address) const;
    void WritePhysical(std::uint32_t address, std::uint8_t value);
};
#endif
