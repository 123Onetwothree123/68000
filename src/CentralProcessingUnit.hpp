#ifndef CENTRALPROCESSINGUNIT_HPP
#define CENTRALPROCESSINGUNIT_HPP
#include <array>
#include <cstdint>
#include "memory.hpp"
#include "decoder.hpp"
#include "instruction.hpp"
#include "operand.hpp"
#include "RegisterIndex.hpp"
#include "machine/machine.hpp"
class CentralProcessingUnit
{
private:
    std::array<std::uint32_t, RegisterCount> Registers{}; // D0-D7 A0-A7 USP SSP SR PC 全32位槽
    bool halted;
    bool stopped{false}; // STOP 后等待可唤醒中断（SR IPL < 7 时）
    std::uint32_t LastPC{0};
    std::uint16_t LastWord{0};
    std::uint64_t InsnCount{0}; // 已执行指令数（指令计数器设备读它）
    memory &Memory;
    decoder Decoder;
    machine::Machine *Machine{nullptr}; // 整机（中断源/定时器）；nullptr = 裸机纯 CPU

    void Push(std::uint32_t value);   // SP = SR.S 位选 USP/SSP
    std::uint32_t Pop();
    void Push16(std::uint16_t value);
    // 带地址错误检测的总线访问：字/长字访问奇地址抛 AddressError（在 step() 捕获建帧）
    struct AddressError
    {
        std::uint32_t Address;
        bool IsWrite;
    };
    std::uint32_t CpuRead(std::uint32_t address, InstructionSize size) const;
    void CpuWrite(std::uint32_t address, std::uint32_t value, InstructionSize size);
    void RaiseAddressError(std::uint32_t address, bool isWrite, bool isFetch);
    std::int32_t AePcBonus{0}; // 地址错误帧保存 PC 的修正（预取时序怪癖，按指令/寻址模式实测拟合）
    bool GetFlag(std::uint8_t bit) const; // SR 槽位低16位的位访问
    void SetFlag(std::uint8_t bit, bool set);
    std::uint32_t GetActiveSP() const;   // A7 = 按 S 位选中的栈指针
    void SetActiveSP(std::uint32_t value);
    std::uint32_t GetAn(std::uint8_t reg) const; // An 访问，A7 走活跃栈指针
    void SetAn(std::uint8_t reg, std::uint32_t value);
    operand ResolveAddress(const instruction &Instruction); // 解析EA，副作用：An自增自减/扩展字推进PC
    operand FetchOperand(const instruction &Instruction);   // = ResolveAddress
    std::uint32_t FetchValue(const operand &Operand, InstructionSize Size) const; // 按操作数取数据值
    void WriteOperand(const operand &Operand, std::uint32_t value, InstructionSize Size); // 按操作数写回
    std::uint32_t FetchImmediate(InstructionSize Size);     // 读立即数扩展字并推进PC
    void HandleException(std::uint8_t vector);
    bool ServiceIrqs();                                     // 向整机查询并服务待处理中断，返回是否服务了中断
    void Execute(const instruction &Instruction);

public:
    ~CentralProcessingUnit() = default;
    CentralProcessingUnit(memory &Memory);
    std::uint32_t GetRegister(std::size_t index) const;
    void SetRegister(std::size_t index, std::uint32_t value);
    std::uint32_t GetRegisterPC() const;
    std::uint16_t GetSR() const;
    void SetSR(std::uint16_t value);
    bool IsHalted() const;
    void reset();
    void step();
    std::uint64_t GetInsnCount() const { return InsnCount; }
    void SetMachine(machine::Machine *machine);
};
#endif
