#include "memory.hpp"
#include <cstdlib>
#include <cstdio>

std::size_t memory::size() const
{
    return data.size();
}
std::uint32_t memory::read(std::uint32_t address, InstructionSize size) const
{
    switch (size)
    {
    case InstructionSize::BYTE:
    {
        return ReadByte(address);
    }
    case InstructionSize::WORD:
    {
        return (static_cast<std::uint32_t>(ReadByte(address)) << 8) | static_cast<std::uint32_t>(ReadByte(address + 1));
    }
    case InstructionSize::LONG:
    {
        return (static_cast<std::uint32_t>(ReadByte(address)) << 24) | (static_cast<std::uint32_t>(ReadByte(address + 1)) << 16) | (static_cast<std::uint32_t>(ReadByte(address + 2)) << 8) | static_cast<std::uint32_t>(ReadByte(address + 3));
    }
    default:
    {
        return 0;
    }
    }
}
void memory::write(std::uint32_t address, std::uint32_t value, InstructionSize size)
{
    switch (size)
    {
    case InstructionSize::BYTE:
    {
        WriteByte(address, static_cast<std::uint8_t>(value));
        break;
    }
    case InstructionSize::WORD:
    {
        WriteByte(address, static_cast<std::uint8_t>(value >> 8));
        WriteByte(address + 1, static_cast<std::uint8_t>(value));
        break;
    }
    case InstructionSize::LONG:
    {
        WriteByte(address, static_cast<std::uint8_t>(value >> 24));
        WriteByte(address + 1, static_cast<std::uint8_t>(value >> 16));
        WriteByte(address + 2, static_cast<std::uint8_t>(value >> 8));
        WriteByte(address + 3, static_cast<std::uint8_t>(value));
        break;
    }
    default:
    {
        break;
    }
    }
}
std::uint8_t memory::ReadByte(std::uint32_t address) const
{
    address &= 0x00FFFFFF; // 68000 只有 24 位地址总线：高位被截断（回绕）
    for (const auto &Region : IoRegions)
    {
        if (address >= Region.Base && address < Region.End)
        {
            return Region.Device->Read(address);
        }
    }
    if (address >= data.size())
    {
        std::fprintf(stderr, "BUS FAULT read addr=0x%08X\n", address);
        std::abort(); // 未映射地址：总线错误（无设备应答）
    }
    return data[address];
}
void memory::WriteByte(std::uint32_t address, std::uint8_t value)
{
    address &= 0x00FFFFFF; // 68000 只有 24 位地址总线：高位被截断（回绕）
    for (const auto &Region : IoRegions)
    {
        if (address >= Region.Base && address < Region.End)
        {
            Region.Device->Write(address, value);
            return;
        }
    }
    if (address >= data.size())
    {
        std::abort();
    }
    if (IsRom(address))
    {
        return; // ROM 区只读（真实 68000 硬件行为：写 ROM 被忽略）
    }
    data[address] = value;
}
void memory::write(const std::vector<std::uint8_t> &image, std::uint32_t base)
{
    for (std::size_t i{0}; i < image.size() && base + i < data.size(); ++i)
    {
        data[base + i] = image[i]; // 装载镜像：物理写，绕过 IO 与 ROM 保护
    }
}
void memory::MapIo(std::uint32_t base, std::uint32_t size, BusDevice &device)
{
    IoRegions.push_back({base, static_cast<std::uint64_t>(base) + size, &device});
}
void memory::AddRomRegion(std::uint32_t base, std::uint32_t size)
{
    RomRegions.push_back({base, base + size});
}
bool memory::IsRom(std::uint32_t address) const
{
    for (const auto &Region : RomRegions)
    {
        if (address >= Region.Base && address < Region.End)
        {
            return true;
        }
    }
    return false;
}
std::uint8_t memory::ReadPhysical(std::uint32_t address) const
{
    if (address >= data.size())
    {
        return 0;
    }
    return data[address];
}
void memory::WritePhysical(std::uint32_t address, std::uint8_t value)
{
    if (address >= data.size() || IsRom(address))
    {
        return;
    }
    data[address] = value;
}
