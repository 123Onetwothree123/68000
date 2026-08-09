#include "CentralProcessingUnit.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstdio>
#include <generated/autoconf.h>
namespace
{
std::uint32_t MaskOf(InstructionSize Size)
{
    if (Size == InstructionSize::BYTE)
    {
        return 0xFF;
    }
    if (Size == InstructionSize::WORD)
    {
        return 0xFFFF;
    }
    return 0xFFFFFFFF;
}
std::uint32_t SignBitOf(InstructionSize Size)
{
    if (Size == InstructionSize::BYTE)
    {
        return 0x80;
    }
    if (Size == InstructionSize::WORD)
    {
        return 0x8000;
    }
    return 0x80000000;
}
std::uint32_t SignExtend(std::uint32_t value, InstructionSize Size)
{
    const auto Mask{MaskOf(Size)};
    const auto Sign{SignBitOf(Size)};
    value &= Mask;
    if (value & Sign)
    {
        value |= ~Mask;
    }
    return value;
}
std::uint32_t SizeBytes(InstructionSize Size)
{
    if (Size == InstructionSize::BYTE)
    {
        return 1;
    }
    if (Size == InstructionSize::WORD)
    {
        return 2;
    }
    return 4;
}
std::uint32_t PostPreDelta(std::uint8_t reg, InstructionSize Size)
{
    // 68000 怪癖：(A7)+/-(A7) 的字节访问按 2 调整（保持栈字对齐）
    return (reg == 7 && Size == InstructionSize::BYTE) ? 2u : SizeBytes(Size);
}
bool TestCondition(std::uint8_t condition, std::uint32_t sr)
{
    const auto N{(sr & (1u << 3)) != 0}; // 真 68000：N=bit3
    const auto Z{(sr & (1u << 2)) != 0};
    const auto V{(sr & (1u << 1)) != 0}; // 真 68000：V=bit1
    const auto C{(sr & (1u << 0)) != 0};
    switch (condition)
    {
    case 0x0:
    {
        return true;
    }
    case 0x1:
    {
        return false;
    }
    case 0x2:
    {
        return !C && !Z;
    }
    case 0x3:
    {
        return C || Z;
    }
    case 0x4:
    {
        return !C;
    }
    case 0x5:
    {
        return C;
    }
    case 0x6:
    {
        return !Z;
    }
    case 0x7:
    {
        return Z;
    }
    case 0x8:
    {
        return !V;
    }
    case 0x9:
    {
        return V;
    }
    case 0xA:
    {
        return !N;
    }
    case 0xB:
    {
        return N;
    }
    case 0xC:
    {
        return N == V;
    }
    case 0xD:
    {
        return N != V;
    }
    case 0xE:
    {
        return !Z && N == V;
    }
    default:
    {
        return Z || N != V;
    }
    }
}
struct OpResult
{
    std::uint32_t value;
    bool carry;
    bool overflow;
};
OpResult DoAdd(std::uint32_t a, std::uint32_t b, InstructionSize Size, bool x)
{
    const auto Mask{MaskOf(Size)};
    const auto Sign{SignBitOf(Size)};
    const auto ua{a & Mask};
    const auto ub{b & Mask};
    const auto Sum{static_cast<std::uint64_t>(ua) + ub + (x ? 1u : 0u)}; // 64 位求和：LONG 的进位会顶出 32 位
    const auto Result{static_cast<std::uint32_t>(Sum) & Mask};
    const auto Overflow{(((~(ua ^ ub)) & (ua ^ Result)) & Sign) != 0};
    return {Result, Sum > Mask, Overflow};
}
OpResult DoSub(std::uint32_t a, std::uint32_t b, InstructionSize Size, bool x)
{
    const auto Mask{MaskOf(Size)};
    const auto Sign{SignBitOf(Size)};
    const auto ua{a & Mask};
    const auto ub{b & Mask};
    const auto Diff{ua - ub - (x ? 1u : 0u)};
    const auto Result{Diff & Mask};
    const auto Overflow{(((ua ^ ub) & (ua ^ Result)) & Sign) != 0};
    const auto Carry{x ? (ua <= ub) : (ua < ub)}; // 无符号借位
    return {Result, Carry, Overflow};
}
struct BcdResult
{
    std::uint8_t value;
    bool carry;
    bool overflow;
};
// 真实 68000 的 BCD：先二进制加减，再按 +6/-6、+0x60/-0x60 修正（算法与阈值均按
// Tom Harte 测试数据=真实硬件行为拟合）：
//  ADD: 低半字节和 >9 则 +6；总和(含进位) > 0x9F 则 C=1 且 +0x60。
//  SUB: 低半字节借位则 -6（记 loBorrow）；总差 < 0 则 C=1，且仅当无 loBorrow 时 -0x60。
//  V = 修正导致符号翻转：ADD 为 二进制和非负→结果负；SUB 为 二进制差负→结果非负。
BcdResult BcdAdd(std::uint32_t a, std::uint32_t b, bool x)
{
    const auto X{static_cast<std::uint32_t>(x ? 1 : 0)};
    const auto Bin8{((a & 0xFF) + (b & 0xFF) + X) & 0xFF};
    auto Res{(a & 0x0F) + (b & 0x0F) + X};
    if (Res > 9)
    {
        Res += 6;
    }
    Res += (a & 0xF0) + (b & 0xF0);
    const auto Carry{Res > 0x9F};
    if (Carry)
    {
        Res += 0x60;
    }
    const auto Value{static_cast<std::uint8_t>(Res)};
    const auto Overflow{(~Bin8 & Value & 0x80) != 0};
    return {Value, Carry, Overflow};
}
BcdResult BcdSub(std::uint32_t a, std::uint32_t b, bool x)
{
    const auto X{static_cast<std::int32_t>(x ? 1 : 0)};
    const auto Bin8{((a & 0xFF) - (b & 0xFF) - X) & 0xFF};
    auto Lo{static_cast<std::int32_t>(a & 0x0F) - static_cast<std::int32_t>(b & 0x0F) - X};
    const auto LoBorrow{Lo < 0};
    if (LoBorrow)
    {
        Lo -= 6;
    }
    const auto Hi{static_cast<std::int32_t>(a & 0xF0) - static_cast<std::int32_t>(b & 0xF0)};
    auto Res{Lo + Hi};
    const auto Carry{Res < 0};
    // -0x60 修正：高半字节借位才修正；若低半字节已借位则 Hi==0 也算借位（硬件实测）
    if (LoBorrow ? (Hi <= 0) : (Hi < 0))
    {
        Res -= 0x60;
    }
    const auto Value{static_cast<std::uint8_t>(Res & 0xFF)};
    const auto Overflow{(Bin8 & ~Value & 0x80) != 0};
    return {Value, Carry, Overflow};
}
}
CentralProcessingUnit::CentralProcessingUnit(memory &Memory) : Memory(Memory)
{
    halted = false;
}
std::uint32_t CentralProcessingUnit::GetRegister(std::size_t index) const
{
    return Registers[index];
}
void CentralProcessingUnit::SetRegister(std::size_t index, std::uint32_t value)
{
    Registers[index] = value;
}
std::uint32_t CentralProcessingUnit::GetRegisterPC() const
{
    return Registers[RegisterIndex::PC];
}
std::uint16_t CentralProcessingUnit::GetSR() const
{
    return static_cast<std::uint16_t>(Registers[RegisterIndex::SR] & 0xFFFF);
}
void CentralProcessingUnit::SetSR(std::uint16_t value)
{
    // 68000 SR 有效位：T(15)、S(13)、IPL(10-8)、XNZVC(4-0)，其余位写入被丢弃
    Registers[RegisterIndex::SR] = value & 0xA71F;
}
bool CentralProcessingUnit::IsHalted() const
{
    return halted;
}
bool CentralProcessingUnit::GetFlag(std::uint8_t bit) const
{
    if (bit < 5)
    {
        static constexpr std::uint8_t FlagBit[5] = {0, 3, 2, 1, 4}; // C,N,Z,V,X → 真68000 SR位（N=bit3,V=bit1）
        return (Registers[RegisterIndex::SR] & (1u << FlagBit[bit])) != 0;
    }
    return (Registers[RegisterIndex::SR] & (1u << bit)) != 0; // S 位（bit13）等直接位
}
void CentralProcessingUnit::SetFlag(std::uint8_t bit, bool set)
{
    if (bit < 5)
    {
        static constexpr std::uint8_t FlagBit[5] = {0, 3, 2, 1, 4}; // C,N,Z,V,X → 真68000 SR位（N=bit3,V=bit1）
        if (set)
        {
            Registers[RegisterIndex::SR] |= 1u << FlagBit[bit];
        }
        else
        {
            Registers[RegisterIndex::SR] &= ~(1u << FlagBit[bit]);
        }
        return;
    }
    if (set)
    {
        Registers[RegisterIndex::SR] |= 1u << bit;
    }
    else
    {
        Registers[RegisterIndex::SR] &= ~(1u << bit);
    }
}
std::uint32_t CentralProcessingUnit::GetActiveSP() const
{
    return GetFlag(13) ? Registers[RegisterIndex::SSP] : Registers[RegisterIndex::USP];
}
void CentralProcessingUnit::SetActiveSP(std::uint32_t value)
{
    if (GetFlag(13))
    {
        Registers[RegisterIndex::SSP] = value;
    }
    else
    {
        Registers[RegisterIndex::USP] = value;
    }
}
std::uint32_t CentralProcessingUnit::GetAn(std::uint8_t reg) const
{
    return reg == 7 ? GetActiveSP() : GetRegister(reg + 8);
}
void CentralProcessingUnit::SetAn(std::uint8_t reg, std::uint32_t value)
{
    if (reg == 7)
    {
        SetActiveSP(value);
    }
    else
    {
        SetRegister(reg + 8, value);
    }
}
void CentralProcessingUnit::Push(std::uint32_t value)
{
    SetActiveSP(GetActiveSP() - 4);
    Memory.write(GetActiveSP(), value, InstructionSize::LONG);
}
std::uint32_t CentralProcessingUnit::Pop()
{
    const auto Value{Memory.read(GetActiveSP(), InstructionSize::LONG)};
    SetActiveSP(GetActiveSP() + 4);
    return Value;
}
void CentralProcessingUnit::Push16(std::uint16_t value)
{
    SetActiveSP(GetActiveSP() - 2);
    Memory.write(GetActiveSP(), value, InstructionSize::WORD);
}
std::uint32_t CentralProcessingUnit::CpuRead(std::uint32_t address, InstructionSize size) const
{
    if (size != InstructionSize::BYTE && (address & 1) != 0)
    {
        throw AddressError{address, false};
    }
    return Memory.read(address, size);
}
void CentralProcessingUnit::CpuWrite(std::uint32_t address, std::uint32_t value, InstructionSize size)
{
    if (size != InstructionSize::BYTE && (address & 1) != 0)
    {
        throw AddressError{address, true};
    }
    Memory.write(address, value, size);
}
void CentralProcessingUnit::RaiseAddressError(std::uint32_t address, bool isWrite, bool isFetch)
{
    // 68000 地址错误帧（14 字节，低地址→高地址）：
    //   状态字(2) | 访问地址(4) | IR(2) | SR(2) | PC(4)
    // 状态字 = IR 高 11 位 | R/W | I/N | FC2-0（硬件把状态位并到指令字低 5 位推出）
    // 保存 PC：数据访问故障 = 故障时 PC-2（+AePcBonus 预取修正）；取指故障 = 故障 PC-4
    const auto OldSr{static_cast<std::uint16_t>(Registers[RegisterIndex::SR] & 0xFFFF)};
    const auto Supervisor{(OldSr & 0x2000) != 0};
    const auto SavedPc{isFetch ? Registers[RegisterIndex::PC] - 4 : Registers[RegisterIndex::PC] - 2 + AePcBonus};
    AePcBonus = 0;
    const auto Fc{static_cast<std::uint16_t>(Supervisor ? (isFetch ? 6 : 5) : (isFetch ? 2 : 1))};
    const auto Status{static_cast<std::uint16_t>((LastWord & 0xFFE0) | (isWrite ? 0 : 0x10) | (isFetch ? 0x08 : 0) | Fc)};
    SetFlag(13, true);                    // 切监督模式后再压栈（SSP）
    SetFlag(15, false);                   // 异常处理清 T（硬件行为）
    Push(SavedPc);
    Push16(OldSr);
    Push16(LastWord);
    Push(address);
    Push16(Status);
    Registers[RegisterIndex::PC] = Memory.read(CONFIG_VECTOR_BASE + 3 * 4, InstructionSize::LONG);
}
void CentralProcessingUnit::reset()
{
    halted = false;
    stopped = false;
    SetSR(0x2700); // S=1, 中断掩码7
    Registers[RegisterIndex::SSP] = Memory.read(CONFIG_RESET_SP, InstructionSize::LONG);
    Registers[RegisterIndex::PC] = Memory.read(CONFIG_RESET_PC, InstructionSize::LONG);
    Registers[RegisterIndex::USP] = Memory.size() - CONFIG_USER_STACK_SIZE; // 用户栈从内存顶部预留
}
void CentralProcessingUnit::step()
{
    if (Machine != nullptr)
    {
        Machine->Tick(*this); // 整机：定时器计数、输入注入（停机/停止状态下也计时）
    }
    if (halted)
    {
        return;
    }
    if (stopped)
    {
        // STOP 后等待中断唤醒
        if (ServiceIrqs())
        {
            stopped = false;
        }
        return;
    }
    const auto Address{Registers[RegisterIndex::PC]};

    ++InsnCount;
    LastPC = Address;
    if ((Address & 1) != 0)
    {
        // 奇地址取指：地址错误（上一条 JMP/Bcc/RTS 等跳到了奇地址）
        RaiseAddressError(Address, false, true);
        return;
    }
    LastWord = Memory.read(Address, InstructionSize::WORD);
    const auto word{LastWord};
    Registers[RegisterIndex::PC] += 2;
    const auto Instruction{Decoder.decode(word)};
    if (Instruction.GetOpcode() == opcode::UNKNOWN)
    {
        if ((word & 0xF000) == 0xA000)
        {
            HandleException(10); // Line-A 异常（向量 0x28）
        }
        else if ((word & 0xF000) == 0xF000)
        {
            HandleException(11); // Line-F 异常（向量 0x2C）
        }
        else
        {
            HandleException(4); // 非法指令（向量 0x10）
        }
        return;
    }
    try
    {
        Execute(Instruction);
    }
    catch (const AddressError &Fault)
    {
        RaiseAddressError(Fault.Address, Fault.IsWrite, false);
        return;
    }
    if (!halted && (Registers[RegisterIndex::PC] & 1) != 0)
    {
        // 跳转目标为奇地址：取下一条指令时故障（帧算在本条之后，与硬件一致）
        RaiseAddressError(Registers[RegisterIndex::PC], false, true);
        return;
    }
    if (!halted)
    {
        ServiceIrqs();
    }
}
bool CentralProcessingUnit::ServiceIrqs()
{
    // 中断源与触发策略全部在整机侧；CPU 只负责压帧、取向量、提升 IPL
    if (Machine == nullptr)
    {
        return false;
    }
    machine::IrqRequest Irq{};
    if (!Machine->PollInterrupt(*this, Irq))
    {
        return false;
    }
    HandleException(Irq.Vector); // 压入中断前的 SR/PC
    Registers[RegisterIndex::SR] = (Registers[RegisterIndex::SR] & ~0x0700u) | (static_cast<std::uint32_t>(Irq.Level) << 8);
    return true;
}
void CentralProcessingUnit::SetMachine(machine::Machine *machine)
{
    Machine = machine;
}
void CentralProcessingUnit::HandleException(std::uint8_t vector)
{
    // 68000 异常帧：SR(2字节)在低地址 + PC(4字节)，共 6 字节
    // 注意：必须压 trap/异常发生时的旧 SR（不含刚设置的 S 位），否则
    // _enter 的 btst #5,(sp) 会把用户模式 trap 误判成监督模式。
    const auto OldSr{static_cast<std::uint16_t>(Registers[RegisterIndex::SR] & 0xFFFF)};
    const auto PushPc{Registers[RegisterIndex::PC]};
    SetFlag(13, true);  // 监督模式
    SetFlag(15, false); // 异常处理清 T（硬件行为）
    Push(PushPc);
    SetActiveSP(GetActiveSP() - 2);
    Memory.write(GetActiveSP(), OldSr, InstructionSize::WORD);
    Registers[RegisterIndex::PC] = Memory.read(CONFIG_VECTOR_BASE + static_cast<std::uint32_t>(vector) * 4, InstructionSize::LONG);
}
std::uint32_t CentralProcessingUnit::FetchImmediate(InstructionSize Size)
{
    std::uint32_t value{0};
    if (Size == InstructionSize::LONG)
    {
        value = Memory.read(Registers[RegisterIndex::PC], InstructionSize::LONG);
        Registers[RegisterIndex::PC] += 4;
    }
    else
    {
        value = Memory.read(Registers[RegisterIndex::PC], InstructionSize::WORD);
        Registers[RegisterIndex::PC] += 2;
    }
    return value;
}
operand CentralProcessingUnit::ResolveAddress(const instruction &Instruction)
{
    const auto Size{Instruction.GetSize()};
    const auto Reg{Instruction.GetRegister()};
    switch (Instruction.GetMode())
    {
    case mode::DataRegister:
    {
        return operand{kind::REGISTER, 0, static_cast<std::uint8_t>(Reg)};
    }
    case mode::AddressRegister:
    {
        return operand{kind::REGISTER, 0, static_cast<std::uint8_t>(Reg + 8)};
    }
    case mode::Indirect:
    {
        return operand{kind::ADDRESS, GetAn(Reg), 0};
    }
    case mode::PostIncrement:
    {
        const auto Address{GetAn(Reg)};
        SetAn(Reg, Address + PostPreDelta(Reg, Size));
        return operand{kind::ADDRESS, Address, 0};
    }
    case mode::PreDecrement:
    {
        const auto Address{GetAn(Reg) - PostPreDelta(Reg, Size)};
        SetAn(Reg, Address);
        return operand{kind::ADDRESS, Address, 0};
    }
    case mode::Displacement:
    {
        const auto Displacement{SignExtend(Memory.read(Registers[RegisterIndex::PC], InstructionSize::WORD), InstructionSize::WORD)};
        Registers[RegisterIndex::PC] += 2;
        return operand{kind::ADDRESS, GetAn(Reg) + Displacement, 0};
    }
    case mode::Indexed:
    {
        const auto Extension{Memory.read(Registers[RegisterIndex::PC], InstructionSize::WORD)};
        Registers[RegisterIndex::PC] += 2;
        const auto IndexRegister{static_cast<std::uint8_t>((Extension >> 12) & 7)};
        const auto IsAddress{(Extension & 0x8000) != 0}; // bit15 = D/A
        const auto Long{(Extension & 0x0800) != 0};      // bit11 = W/L
        const auto Index{IsAddress ? GetAn(IndexRegister) : GetRegister(IndexRegister)}; // 索引为 A7 时须走活跃栈指针
        const auto IndexValue{Long ? Index : SignExtend(Index, InstructionSize::WORD)};
        const auto Displacement{SignExtend(static_cast<std::uint32_t>(Extension & 0xFF), InstructionSize::BYTE)};
        return operand{kind::ADDRESS, GetAn(Reg) + IndexValue + Displacement, 0};
    }
    case mode::AbsoluteWord:
    {
        const auto Address{SignExtend(Memory.read(Registers[RegisterIndex::PC], InstructionSize::WORD), InstructionSize::WORD)};
        Registers[RegisterIndex::PC] += 2;
        return operand{kind::ADDRESS, Address, 0};
    }
    case mode::AbsoluteLong:
    {
        const auto Address{Memory.read(Registers[RegisterIndex::PC], InstructionSize::LONG)};
        Registers[RegisterIndex::PC] += 4;
        return operand{kind::ADDRESS, Address, 0};
    }
    case mode::PCDisplacement:
    {
        const auto Displacement{SignExtend(Memory.read(Registers[RegisterIndex::PC], InstructionSize::WORD), InstructionSize::WORD)};
        Registers[RegisterIndex::PC] += 2;
        return operand{kind::ADDRESS, Registers[RegisterIndex::PC] - 2 + Displacement, 0}; // 基准 = 指令地址+2
    }
    case mode::PCIndexed:
    {
        const auto Extension{Memory.read(Registers[RegisterIndex::PC], InstructionSize::WORD)};
        Registers[RegisterIndex::PC] += 2;
        const auto IndexRegister{static_cast<std::uint8_t>((Extension >> 12) & 7)};
        const auto IsAddress{(Extension & 0x8000) != 0}; // bit15 = D/A
        const auto Long{(Extension & 0x0800) != 0};      // bit11 = W/L
        const auto Index{IsAddress ? GetAn(IndexRegister) : GetRegister(IndexRegister)}; // 索引为 A7 时须走活跃栈指针
        const auto IndexValue{Long ? Index : SignExtend(Index, InstructionSize::WORD)};
        const auto Displacement{SignExtend(static_cast<std::uint32_t>(Extension & 0xFF), InstructionSize::BYTE)};
        return operand{kind::ADDRESS, Registers[RegisterIndex::PC] - 2 + IndexValue + Displacement, 0}; // 基准 = 指令地址+2
    }
    case mode::Immediate:
    {
        return operand{kind::IMMEDIATE, FetchImmediate(Size), 0};
    }
    case mode::SR:
    case mode::CCR:
    {
        return operand{kind::REGISTER, 0, static_cast<std::uint8_t>(RegisterIndex::SR)};
    }
    case mode::USP:
    {
        return operand{kind::REGISTER, 0, static_cast<std::uint8_t>(RegisterIndex::USP)};
    }
    default:
    {
        return operand{kind::NONE, 0, 0};
    }
    }
}
operand CentralProcessingUnit::FetchOperand(const instruction &Instruction)
{
    return ResolveAddress(Instruction);
}
std::uint32_t CentralProcessingUnit::FetchValue(const operand &Operand, InstructionSize Size) const
{
    switch (Operand.GetKind())
    {
    case kind::ADDRESS:
    {
        return CpuRead(Operand.GetValue(), Size);
    }    case kind::IMMEDIATE:
    {
        return Operand.GetValue();
    }
    case kind::REGISTER:
    {
        const auto Reg{Operand.GetRegister()};
        if (Reg == RegisterIndex::SR)
        {
            return Registers[Reg] & 0xFFFF;
        }
        if (Reg == RegisterIndex::A7)
        {
            return GetActiveSP();
        }
        return Registers[Reg];
    }
    default:
    {
        return 0;
    }
    }
}
void CentralProcessingUnit::WriteOperand(const operand &Operand, std::uint32_t value, InstructionSize Size)
{
    const auto Mask{MaskOf(Size)};
    switch (Operand.GetKind())
    {
    case kind::ADDRESS:
    {
        CpuWrite(Operand.GetValue(), value, Size);
        break;
    }
    case kind::REGISTER:
    {
        const auto Reg{Operand.GetRegister()};
        if (Reg == RegisterIndex::SR)
        {
            SetSR(static_cast<std::uint16_t>(value));
            break;
        }
        if (Reg == RegisterIndex::USP)
        {
            SetRegister(Reg, value);
            break;
        }
        if (Reg == RegisterIndex::A7)
        {
            SetActiveSP(value);
            break;
        }
        SetRegister(Reg, (GetRegister(Reg) & ~Mask) | (value & Mask));
        break;
    }
    default:
    {
        break;
    }
    }
}
void CentralProcessingUnit::Execute(const instruction &Instruction)
{
    if (Instruction.GetOpcode() == opcode::UNKNOWN)
    {
        HandleException(4);
        return;
    }
    const auto Size{Instruction.GetSize()};
    const auto word{Instruction.GetWord()};
    const auto Mask{MaskOf(Size)};
    const auto Sign{SignBitOf(Size)};
    const auto Op{Instruction.GetOpcode()};
    const auto SetNZ{[&](std::uint32_t value)
                     {
                         SetFlag(1, (value & Sign) != 0);
                         SetFlag(2, (value & Mask) == 0);
                     }};
    // ===== 双寄存器特殊指令：不走统一操作数解析 =====
    if (Op == opcode::ADDX || Op == opcode::SUBX || Op == opcode::ABCD || Op == opcode::SBCD)
    {
        if (Instruction.GetMode() == mode::PreDecrement)
        {
            // 先解析源再解析目标：Rx==Ry 时寄存器实际被减两次（源在低地址侧）
            const auto Rx{static_cast<std::uint8_t>((word >> 9) & 7)};
            const auto Ry{static_cast<std::uint8_t>(word & 7)};
            std::uint32_t Dest{0};
            std::uint32_t A{0}, B{0};
            if (Size == InstructionSize::LONG)
            {
                // 长字预减：每个操作数 An-=2 读低字、再 An-=2 读高字（硬件实测顺序）
                auto S{GetAn(Ry) - 2};
                SetAn(Ry, S);
                const auto SrcLo{CpuRead(S, InstructionSize::WORD)};
                S -= 2;
                SetAn(Ry, S);
                const auto SrcHi{CpuRead(S, InstructionSize::WORD)};
                B = (SrcHi << 16) | SrcLo;
                auto D{GetAn(Rx) - 2};
                SetAn(Rx, D);
                const auto DstLo{CpuRead(D, InstructionSize::WORD)};
                D -= 2;
                SetAn(Rx, D);
                const auto DstHi{CpuRead(D, InstructionSize::WORD)};
                A = (DstHi << 16) | DstLo;
                Dest = D;
            }
            else
            {
                // 源先减先读、目的后减后读：源读故障时目的寄存器不变（硬件实测）
                const auto Src{GetAn(Ry) - PostPreDelta(Ry, Size)};
                SetAn(Ry, Src);
                B = CpuRead(Src, Size);
                Dest = GetAn(Rx) - PostPreDelta(Rx, Size);
                SetAn(Rx, Dest);
                A = CpuRead(Dest, Size);
            }
            if (Op == opcode::ADDX || Op == opcode::SUBX)
            {
                // X 扩展指令：入位来自 X（不是 C）；Z 只清不置（多精度比较依赖：Z=1 当且仅当所有部分都为 0）
                if (Op == opcode::ADDX)
                {
                    const auto R{DoAdd(A, B, Size, GetFlag(4))};
                    SetFlag(0, R.carry);
                    SetFlag(4, R.carry);
                    SetFlag(3, R.overflow);
                    CpuWrite(Dest, R.value, Size);
                    SetFlag(1, (R.value & Sign) != 0);
                    if (R.value != 0)
                    {
                        SetFlag(2, false);
                    }
                }
                else
                {
                    const auto R{DoSub(A, B, Size, GetFlag(4))};
                    SetFlag(0, R.carry);
                    SetFlag(4, R.carry);
                    SetFlag(3, R.overflow);
                    CpuWrite(Dest, R.value, Size);
                    SetFlag(1, (R.value & Sign) != 0);
                    if (R.value != 0)
                    {
                        SetFlag(2, false);
                    }
                }
            }
            else
            {
                // ABCD/SBCD：入位来自 X；Z 只清不置；V = 二进制加減的溢出（硬件实测行为）
                const auto R{Op == opcode::ABCD ? BcdAdd(A, B, GetFlag(4)) : BcdSub(A, B, GetFlag(4))};
                CpuWrite(Dest, R.value, InstructionSize::BYTE);
                SetFlag(0, R.carry);
                SetFlag(4, R.carry);
                SetFlag(1, (R.value & 0x80) != 0);
                if (R.value != 0)
                {
                    SetFlag(2, false);
                }
                SetFlag(3, R.overflow);
            }
            return;
        }
        // rr 形式：源 = bits 2-0，目标 = bits 11-9
        const auto SrcReg{word & 7};
        const auto DestReg{(word >> 9) & 7};
        const auto A{GetRegister(DestReg)};
        const auto B{GetRegister(SrcReg)};
        if (Op == opcode::ADDX || Op == opcode::SUBX)
        {
            if (Op == opcode::ADDX)
            {
                const auto R{DoAdd(A, B, Size, GetFlag(4))};
                SetFlag(0, R.carry);
                SetFlag(4, R.carry);
                SetFlag(3, R.overflow);
                SetRegister(DestReg, (A & ~Mask) | (R.value & Mask));
                SetFlag(1, (R.value & Sign) != 0);
                if (R.value != 0)
                {
                    SetFlag(2, false);
                }
            }
            else
            {
                const auto R{DoSub(A, B, Size, GetFlag(4))};
                SetFlag(0, R.carry);
                SetFlag(4, R.carry);
                SetFlag(3, R.overflow);
                SetRegister(DestReg, (A & ~Mask) | (R.value & Mask));
                SetFlag(1, (R.value & Sign) != 0);
                if (R.value != 0)
                {
                    SetFlag(2, false);
                }
            }
        }
        else
        {
            const auto R{Op == opcode::ABCD ? BcdAdd(A, B, GetFlag(4)) : BcdSub(A, B, GetFlag(4))};
            SetRegister(DestReg, (A & ~0xFFu) | R.value);
            SetFlag(0, R.carry);
            SetFlag(4, R.carry);
            SetFlag(1, (R.value & 0x80) != 0);
            if (R.value != 0)
            {
                SetFlag(2, false);
            }
            SetFlag(3, R.overflow);
        }
        return;
    }
    if (Op == opcode::CMPM)
    {
        // 先源后目的、读成功后才自增：Ax==Ay 时实际自增两次；读故障时对应 An 不变
        const auto Ax{static_cast<std::uint8_t>((word >> 9) & 7)};
        const auto Ay{static_cast<std::uint8_t>(word & 7)};
        const auto Src{GetAn(Ay)};
        SetAn(Ay, Src + PostPreDelta(Ay, Size)); // 先自增后读：读故障时 An 已更新（硬件实测）
        const auto B{CpuRead(Src, Size)};
        const auto Dest{GetAn(Ax)};
        SetAn(Ax, Dest + PostPreDelta(Ax, Size));
        const auto A{CpuRead(Dest, Size)};
        const auto R{DoSub(A, B, Size, false)};
        SetFlag(1, (R.value & Sign) != 0);
        SetFlag(2, (R.value & Mask) == 0);
        SetFlag(3, R.overflow);
        SetFlag(0, R.carry); // CMP 设置 C，不修改 X
        return;
    }
    if (Op == opcode::MOVEM)
    {
        const auto List{FetchImmediate(InstructionSize::WORD)};
        const auto ToMemory{(word & 0x0400) == 0}; // 0x48xx=写内存（regs→ea）、0x4Cxx=读内存（ea→regs）
        // 68000 按字传输：长字拆成两次字访问。预减存储：An-=2 写低字、An-=2 写高字，写成功才更新 An；
        // 后增装载：每个字访问前先 An+=2（首个读故障时 An 已 +2，硬件实测）。
        const auto RegValue{[&](std::uint8_t reg) { return reg < 8 ? GetRegister(reg) : GetAn(static_cast<std::uint8_t>(reg - 8)); }};
        // 预减存储若基址寄存器在列表中，存的是它的原始值（在任何递减之前，硬件实测）
        const auto OrigBase{GetAn(Instruction.GetRegister())};
        const auto StoreValue{[&](std::uint8_t reg) {
            return (reg == Instruction.GetRegister() + 8 && Instruction.GetMode() == mode::PreDecrement) ? OrigBase : RegValue(reg);
        }};
        if (ToMemory)
        {
            if (Instruction.GetMode() == mode::PreDecrement)
            {
                auto Address{GetAn(Instruction.GetRegister())};
                for (int i{0}; i < 16; ++i)
                {
                    if (List & (1u << i))
                    {
                        const auto Reg{static_cast<std::uint8_t>(15 - i)}; // 压栈：A7 先压（最高地址），D0 最后（最低地址）
                        const auto Value{StoreValue(Reg)};
                        if (Size == InstructionSize::LONG)
                        {
                            Address -= 2;
                            CpuWrite(Address, Value & 0xFFFF, InstructionSize::WORD);
                            SetAn(Instruction.GetRegister(), Address);
                            Address -= 2;
                            CpuWrite(Address, Value >> 16, InstructionSize::WORD);
                            SetAn(Instruction.GetRegister(), Address);
                        }
                        else
                        {
                            Address -= 2;
                            CpuWrite(Address, Value, InstructionSize::WORD);
                            SetAn(Instruction.GetRegister(), Address);
                        }
                    }
                }
            }
            else
            {
                auto Address{ResolveAddress(Instruction).GetValue()};
                for (int i{0}; i < 16; ++i)
                {
                    if (List & (1u << i))
                    {
                        const auto Reg{static_cast<std::uint8_t>(i)}; // 非压栈：D0 存最低地址（升序）
                        CpuWrite(Address, RegValue(Reg), Size);
                        Address += SizeBytes(Size);
                    }
                }
            }
        }
        else
        {
            const auto PostInc{Instruction.GetMode() == mode::PostIncrement};
            auto Address{PostInc ? GetAn(Instruction.GetRegister()) : ResolveAddress(Instruction).GetValue()};
            for (int i{0}; i < 16; ++i)
            {
                if (List & (1u << i))
                {
                    const auto Reg{static_cast<std::uint8_t>(i)}; // 弹栈位图标准：bit i = r_i；最低地址 = 最小寄存器
                    if (PostInc)
                    {
                        // 逐字先自增再读；被后增的 An 即使在列表里也忽略装载值（自增生效，硬件实测）
                        std::uint32_t Value{0};
                        if (Size == InstructionSize::LONG)
                        {
                            Address += 2;
                            SetAn(Instruction.GetRegister(), Address);
                            Value = CpuRead(Address - 2, InstructionSize::WORD) << 16;
                            Address += 2;
                            SetAn(Instruction.GetRegister(), Address);
                            Value |= CpuRead(Address - 2, InstructionSize::WORD);
                        }
                        else
                        {
                            Address += 2;
                            SetAn(Instruction.GetRegister(), Address);
                            Value = SignExtend(CpuRead(Address - 2, InstructionSize::WORD), InstructionSize::WORD);
                        }
                        if (Reg != Instruction.GetRegister() + 8)
                        {
                            if (Reg < 8)
                            {
                                SetRegister(Reg, Value);
                            }
                            else
                            {
                                SetAn(static_cast<std::uint8_t>(Reg - 8), Value);
                            }
                        }
                    }
                    else
                    {
                        const auto Raw{CpuRead(Address, Size)};
                        const auto Value{Size == InstructionSize::WORD ? SignExtend(Raw, InstructionSize::WORD) : Raw}; // MOVEM.W 装载符号扩展
                        if (Reg < 8)
                        {
                            SetRegister(Reg, Value);
                        }
                        else
                        {
                            SetAn(static_cast<std::uint8_t>(Reg - 8), Value);
                        }
                        Address += SizeBytes(Size);
                    }
                }
            }
        }
        return;
    }
    // ===== 统一操作数解析 =====
    const auto IsImmediateForm{Op == opcode::ADDI || Op == opcode::SUBI || Op == opcode::CMPI || Op == opcode::ANDI || Op == opcode::ORI || Op == opcode::EORI};
    std::uint32_t Imm{0};
    if (IsImmediateForm)
    {
        Imm = FetchImmediate(Size);
    }
    if ((word & 0x0F00) == 0x0800 && (Op == opcode::BTST || Op == opcode::BCHG || Op == opcode::BCLR || Op == opcode::BSET))
    {
        Imm = FetchImmediate(InstructionSize::BYTE); // 静态位号（0000 1000 xx 形式）
    }
    const auto Operand{FetchOperand(Instruction)};
    // LEA/PEA/JMP/JSR/MOVE from SR 只算地址不写前读：真 68000 不会读操作数内存，
    // 统一预读会在奇 EA 上产生不存在的读故障（且状态字 R/W 位错误）
    const auto NoOperandRead{Op == opcode::LEA || Op == opcode::PEA || Op == opcode::JMP || Op == opcode::JSR || Op == opcode::MOVE_FROM_SR};
    const auto Value{NoOperandRead ? 0u : FetchValue(Operand, Size)};
    switch (Op)
    {
    case opcode::MOVE:
    case opcode::MOVEA:
    {
        auto NewValue{Value};
        if (Op == opcode::MOVEA)
        {
            NewValue = SignExtend(NewValue, Size);
        }
        else if (Size != InstructionSize::LONG)
        {
            NewValue &= Mask;
        }
        // 标志在目的写之前设置（硬件顺序：写故障的帧里已是新 SR）
        if (Op == opcode::MOVE)
        {
            SetFlag(1, (NewValue & Sign) != 0);
            SetFlag(2, (NewValue & Mask) == 0);
            SetFlag(3, false);
            SetFlag(0, false);
        }
        const auto DestMode{static_cast<std::uint8_t>((word >> 6) & 7)};
        const auto DestReg{static_cast<std::uint8_t>((word >> 9) & 7)};
        if (DestMode == 0)
        {
            // 68000：MOVE.W/B 到 Dn 只改低 16/8 位，高 16 位保留（如 MOVE.W (a0),d5）
            if (Size == InstructionSize::LONG)
            {
                SetRegister(DestReg, NewValue);
            }
            else
            {
                SetRegister(DestReg, (GetRegister(DestReg) & ~Mask) | (NewValue & Mask));
            }
        }
        else if (DestMode == 1)
        {
            SetAn(DestReg, NewValue); // MOVEA 目标 An
        }
        else
        {
            // 目的内存寻址：010-(An) 011-(An)+ 100-(An)- 101-d16(An) 110-d8(An,Xn) 111-abs
            std::uint32_t DestAddress{0};
            switch (DestMode)
            {
            case 2:
            {
                DestAddress = GetAn(DestReg);
                break;
            }
            case 3:
            {
                // (An)+ 目的：写成功后才自增（写故障时 An 不变，硬件实测）
                DestAddress = GetAn(DestReg);
                break;
            }
            case 4:
            {
                if (Size == InstructionSize::LONG)
                {
                    // -(An) 长字写：An-=2 写低字，再 An-=2 写高字（硬件实测顺序）
                    auto Address{GetAn(DestReg) - 2};
                    SetAn(DestReg, Address);
                    AePcBonus = 2; // 写前多预取一个指令字
                    CpuWrite(Address, NewValue & 0xFFFF, InstructionSize::WORD);
                    Address -= 2;
                    SetAn(DestReg, Address);
                    CpuWrite(Address, NewValue >> 16, InstructionSize::WORD);
                    AePcBonus = 0;
                    break;
                }
                DestAddress = GetAn(DestReg) - PostPreDelta(DestReg, Size);
                SetAn(DestReg, DestAddress);
                break;
            }
            case 5:
            {
                DestAddress = GetAn(DestReg) + SignExtend(FetchImmediate(InstructionSize::WORD), InstructionSize::WORD);
                break;
            }
            case 6:
            {
                const auto Extension{FetchImmediate(InstructionSize::WORD)};
                const auto IndexRegister{static_cast<std::uint8_t>((Extension >> 12) & 7)};
                const auto IsAddress{(Extension & 0x8000) != 0}; // bit15 = D/A
                const auto Long{(Extension & 0x0800) != 0};      // bit11 = W/L
                const auto Index{IsAddress ? GetAn(IndexRegister) : GetRegister(IndexRegister)}; // 索引为 A7 时须走活跃栈指针
                const auto IndexValue{Long ? Index : SignExtend(Index, InstructionSize::WORD)};
                const auto Displacement{SignExtend(static_cast<std::uint32_t>(Extension & 0xFF), InstructionSize::BYTE)};
                DestAddress = GetAn(DestReg) + IndexValue + Displacement;
                break;
            }
            default:
            {
                if (DestReg == 0)
                {
                    DestAddress = SignExtend(FetchImmediate(InstructionSize::WORD), InstructionSize::WORD);
                }
                else if (DestReg == 1)
                {
                    DestAddress = FetchImmediate(InstructionSize::LONG);
                }
                break;
            }
            }
            // -(An) 目的：硬件在写前多预取一个指令字，写故障时保存 PC 多 +2
            if (DestMode == 4 && Size != InstructionSize::LONG) // 长字已在上面分支写完
            {
                AePcBonus = 2;
                CpuWrite(DestAddress, NewValue, Size);
                AePcBonus = 0;
            }
            else if (DestMode != 4)
            {
                // abs.l 目的 + 带扩展字/预减的源：第二个目的扩展字未及时消耗，保存 PC 少 2（硬件实测）
                if (DestMode == 7 && DestReg == 1)
                {
                    const auto M{Instruction.GetMode()};
                    if (M != mode::DataRegister && M != mode::AddressRegister && M != mode::Immediate)
                    {
                        AePcBonus = -2;
                    }
                }
                CpuWrite(DestAddress, NewValue, Size);
                AePcBonus = 0;
                if (DestMode == 3)
                {
                    SetAn(DestReg, DestAddress + PostPreDelta(DestReg, Size));
                }
            }
        }
        break;
    }
    case opcode::MOVEQ:
    {
        const auto NewValue{SignExtend(static_cast<std::uint32_t>(word & 0xFF), InstructionSize::BYTE)};
        SetRegister(Instruction.GetRegister(), NewValue);
        SetFlag(1, (NewValue & 0x80000000) != 0);
        SetFlag(2, NewValue == 0);
        SetFlag(3, false);
        SetFlag(0, false);
        break;
    }
    case opcode::LEA:
    {
        SetAn(static_cast<std::uint8_t>((word >> 9) & 7), Operand.GetValue());
        break;
    }
    case opcode::PEA:
    {
        Push(Operand.GetValue());
        break;
    }
    case opcode::MOVE_FROM_SR:
    {
        // 68000 怪癖：MOVE from SR 到内存会先读一次目的地址（奇地址时是读故障而非写故障）
        if (Operand.GetKind() == kind::ADDRESS)
        {
            CpuRead(Operand.GetValue(), InstructionSize::WORD);
        }
        WriteOperand(Operand, Registers[RegisterIndex::SR] & 0xFFFF, Size);
        break;
    }
    case opcode::MOVE_TO_CCR:
    {
        SetRegister(RegisterIndex::SR, (Registers[RegisterIndex::SR] & 0xFF00) | (Value & 0x1F)); // CCR 仅低 5 位
        break;
    }
    case opcode::MOVE_TO_SR:
    {
        SetSR(static_cast<std::uint16_t>(Value)); // SetSR 掩掉无效位
        break;
    }
    case opcode::MOVE_USP:
    {
        // 0x4E6n：bit3=0 → move An,USP（写 USP）；bit3=1 → move USP,An（读 USP）
        const auto Reg{static_cast<std::uint8_t>(word & 7)};
        if (word & 0x0008)
        {
            SetAn(Reg, Registers[RegisterIndex::USP]);
        }
        else
        {
            SetRegister(RegisterIndex::USP, GetAn(Reg));
        }
        break;
    }
    case opcode::SWAP:
    {
        const auto Old{GetRegister(Instruction.GetRegister())};
        const auto New{(Old >> 16) | (Old << 16)};
        SetRegister(Instruction.GetRegister(), New);
        SetFlag(1, (New & 0x80000000) != 0);
        SetFlag(2, New == 0);
        SetFlag(3, false);
        SetFlag(0, false);
        break;
    }
    case opcode::EXT:
    {
        const auto Reg{Instruction.GetRegister()};
        // EXT.W：低字节符号扩展到字，高 16 位保留；EXT.L：字符号扩展到全 32 位
        const auto NewValue{Size == InstructionSize::WORD ? (GetRegister(Reg) & 0xFFFF0000u) | (SignExtend(GetRegister(Reg), InstructionSize::BYTE) & 0xFFFF) : SignExtend(GetRegister(Reg), InstructionSize::WORD)};
        SetRegister(Reg, NewValue);
        SetFlag(1, (NewValue & Sign) != 0);
        SetFlag(2, (NewValue & Mask) == 0);
        SetFlag(3, false);
        SetFlag(0, false);
        break;
    }
    case opcode::EXG:
    {
        // opmode = bits 7-3：01000=Dn↔Dn，01001=An↔An，10001=Dn↔An
        const auto Opmode{(word >> 3) & 0x1F};
        const auto Rx{static_cast<std::uint8_t>((word >> 9) & 7)};
        const auto Ry{static_cast<std::uint8_t>(word & 7)};
        if (Opmode == 0x08)
        {
            const auto Temp{GetRegister(Rx)};
            SetRegister(Rx, GetRegister(Ry));
            SetRegister(Ry, Temp);
        }
        else if (Opmode == 0x09)
        {
            const auto Temp{GetAn(Rx)};
            SetAn(Rx, GetAn(Ry));
            SetAn(Ry, Temp);
        }
        else
        {
            const auto Temp{GetRegister(Rx)};
            SetRegister(Rx, GetAn(Ry));
            SetAn(Ry, Temp);
        }
        break;
    }
    case opcode::MOVEP:
    {
        const auto Dn{static_cast<std::uint8_t>((word >> 9) & 7)};
        const auto Base{GetAn(static_cast<std::uint8_t>(word & 7)) + SignExtend(FetchImmediate(InstructionSize::WORD), InstructionSize::WORD)}; // A7 走活跃栈指针
        const auto Bytes{SizeBytes(Size)};
        if ((word & 0x80) != 0) // opmode bit7=1 → Dn -> memory（110/111）
        {
            for (std::uint32_t i{0}; i < Bytes; ++i)
            {
                Memory.write(Base + i * 2, (GetRegister(Dn) >> ((Bytes - 1 - i) * 8)) & 0xFF, InstructionSize::BYTE);
            }
        }
        else // memory -> Dn
        {
            auto NewValue{0u};
            for (std::uint32_t i{0}; i < Bytes; ++i)
            {
                NewValue |= Memory.read(Base + i * 2, InstructionSize::BYTE) << ((Bytes - 1 - i) * 8);
            }
            // MOVEP.W 只装载低 16 位，高 16 位保留
            SetRegister(Dn, Size == InstructionSize::WORD ? (GetRegister(Dn) & 0xFFFF0000u) | NewValue : NewValue);
        }
        break;
    }
    case opcode::ADD:
    case opcode::SUB:
    {
        const auto ToMemory{(word & 0x0100) != 0};
        const auto Dn{static_cast<std::uint8_t>((word >> 9) & 7)};
        if (Op == opcode::ADD)
        {
            const auto A{ToMemory ? GetRegister(Dn) : Value};
            const auto B{ToMemory ? Value : GetRegister(Dn)};
            const auto R{DoAdd(A, B, Size, false)};
            SetFlag(0, R.carry);
            SetFlag(4, R.carry);
            SetFlag(3, R.overflow);
            if (ToMemory)
            {
                WriteOperand(Operand, R.value, Size);
            }
            else
            {
                SetRegister(Dn, (GetRegister(Dn) & ~Mask) | (R.value & Mask));
            }
            SetNZ(R.value);
        }
        else
        {
            const auto A{ToMemory ? Value : GetRegister(Dn)}; // 被减数
            const auto B{ToMemory ? GetRegister(Dn) : Value}; // 减数
            const auto R{DoSub(A, B, Size, false)};
            SetFlag(0, R.carry);
            SetFlag(4, R.carry);
            SetFlag(3, R.overflow);
            if (ToMemory)
            {
                WriteOperand(Operand, R.value, Size);
            }
            else
            {
                SetRegister(Dn, (GetRegister(Dn) & ~Mask) | (R.value & Mask));
            }
            SetNZ(R.value);
        }
        break;
    }
    case opcode::ADDA:
    case opcode::SUBA:
    case opcode::CMPA:
    {
        const auto An{static_cast<std::uint8_t>((word >> 9) & 7)}; // 走 GetAn/SetAn：A7 = 活跃栈指针
        const auto B{SignExtend(Value, Size)};
        if (Op == opcode::ADDA)
        {
            SetAn(An, GetAn(An) + B);
        }
        else if (Op == opcode::SUBA)
        {
            SetAn(An, GetAn(An) - B);
        }
        else
        {
            const auto R{DoSub(GetAn(An), B, InstructionSize::LONG, false)};
            SetFlag(1, (R.value & 0x80000000) != 0);
            SetFlag(2, R.value == 0);
            SetFlag(3, R.overflow);
            SetFlag(0, R.carry); // CMP 设置 C，不修改 X
        }
        break;
    }
    case opcode::ADDI:
    case opcode::SUBI:
    case opcode::CMPI:
    {
        if (Op == opcode::ADDI)
        {
            const auto R{DoAdd(Value, Imm, Size, false)};
            SetFlag(0, R.carry);
            SetFlag(4, R.carry);
            SetFlag(3, R.overflow);
            WriteOperand(Operand, R.value, Size);
            SetNZ(R.value);
        }
        else if (Op == opcode::SUBI)
        {
            const auto R{DoSub(Value, Imm, Size, false)};
            SetFlag(0, R.carry);
            SetFlag(4, R.carry);
            SetFlag(3, R.overflow);
            WriteOperand(Operand, R.value, Size);
            SetNZ(R.value);
        }
        else
        {
            const auto R{DoSub(Value, Imm, Size, false)};
            SetFlag(1, (R.value & Sign) != 0);
            SetFlag(2, (R.value & Mask) == 0);
            SetFlag(3, R.overflow);
            SetFlag(0, R.carry); // CMP 设置 C，不修改 X
        }
        break;
    }
    case opcode::ADDQ:
    case opcode::SUBQ:
    {
        const auto Data{static_cast<std::uint32_t>((word >> 9) & 7)};
        const auto Quantity{Data == 0 ? 8u : Data};
        // 68000：ADDQ/SUBQ 作用于地址寄存器（An）时不改变条件码
        const auto IsAddressReg{Operand.GetKind() == kind::REGISTER && Operand.GetRegister() >= 8};
        if (Op == opcode::ADDQ)
        {
            const auto R{DoAdd(Value, Quantity, Size, false)};
            if (!IsAddressReg)
            {
                SetFlag(0, R.carry);
                SetFlag(4, R.carry);
                SetFlag(3, R.overflow);
                SetNZ(R.value);
            }
            WriteOperand(Operand, R.value, Size);
        }
        else
        {
            const auto R{DoSub(Value, Quantity, Size, false)};
            if (!IsAddressReg)
            {
                SetFlag(0, R.carry);
                SetFlag(4, R.carry);
                SetFlag(3, R.overflow);
                SetNZ(R.value);
            }
            WriteOperand(Operand, R.value, Size);
        }
        break;
    }
    case opcode::CMP:
    {
        const auto Dn{static_cast<std::uint8_t>((word >> 9) & 7)};
        const auto R{DoSub(GetRegister(Dn), Value, Size, false)};
        SetFlag(1, (R.value & Sign) != 0);
        SetFlag(2, (R.value & Mask) == 0);
        SetFlag(3, R.overflow);
        SetFlag(0, R.carry); // CMP 设置 C，不修改 X
        break;
    }
    case opcode::AND:
    case opcode::OR:
    case opcode::EOR:
    case opcode::ANDI:
    case opcode::ORI:
    case opcode::EORI:
    {
        if (Instruction.GetMode() == mode::CCR || Instruction.GetMode() == mode::SR)
        {
            auto Sr{Registers[RegisterIndex::SR] & 0xFFFF};
            const auto Imm8{static_cast<std::uint8_t>(Imm & 0x1F)};   // CCR 仅低 5 位
            const auto Imm16{static_cast<std::uint16_t>(Imm & 0xA71F)}; // SR 掩掉无效位
            if (Op == opcode::ANDI)
            {
                Sr = Instruction.GetMode() == mode::CCR ? (Sr & 0xFF00) | (Sr & Imm8) : Sr & Imm16;
            }
            else if (Op == opcode::ORI)
            {
                Sr = Instruction.GetMode() == mode::CCR ? (Sr & 0xFF00) | ((Sr & 0xFF) | Imm8) : Sr | Imm16;
            }
            else
            {
                Sr = Instruction.GetMode() == mode::CCR ? (Sr & 0xFF00) | ((Sr & 0xFF) ^ Imm8) : Sr ^ Imm16;
            }
            SetSR(static_cast<std::uint16_t>(Sr));
            break;
        }
        const auto Dn{static_cast<std::uint8_t>((word >> 9) & 7)};
        if (Op == opcode::ANDI || Op == opcode::ORI || Op == opcode::EORI)
        {
            std::uint32_t Result{0};
            if (Op == opcode::ANDI)
            {
                Result = Value & Imm;
            }
            else if (Op == opcode::ORI)
            {
                Result = Value | Imm;
            }
            else
            {
                Result = Value ^ Imm;
            }
            SetFlag(3, false);
            SetFlag(0, false);
            WriteOperand(Operand, Result, Size);
            SetNZ(Result);
            break;
        }
        const auto ToMemory{(word & 0x0100) != 0};
        const auto A{ToMemory ? GetRegister(Dn) : Value};
        const auto B{ToMemory ? Value : GetRegister(Dn)};
        std::uint32_t Result{0};
        if (Op == opcode::AND)
        {
            Result = A & B;
        }
        else if (Op == opcode::OR)
        {
            Result = A | B;
        }
        else
        {
            Result = A ^ B;
        }
        SetFlag(3, false);
        SetFlag(0, false);
        if (ToMemory)
        {
            WriteOperand(Operand, Result, Size);
        }
        else
        {
            SetRegister(Dn, (GetRegister(Dn) & ~Mask) | (Result & Mask));
        }
        SetNZ(Result);
        break;
    }
    case opcode::NOT:
    case opcode::NEG:
    case opcode::NEGX:
    case opcode::CLR:
    case opcode::TST:
    {
        if (Op == opcode::CLR)
        {
            WriteOperand(Operand, 0, Size);
            SetFlag(1, false);
            SetFlag(2, true);
            SetFlag(3, false);
            SetFlag(0, false);
        }
        else if (Op == opcode::TST)
        {
            SetFlag(1, (Value & Sign) != 0);
            SetFlag(2, (Value & Mask) == 0);
            SetFlag(3, false);
            SetFlag(0, false);
        }
        else if (Op == opcode::NOT)
        {
            const auto Result{(~Value) & Mask};
            WriteOperand(Operand, Result, Size);
            SetFlag(3, false);
            SetFlag(0, false);
            SetNZ(Result);
        }
        else
        {
            const auto R{Op == opcode::NEG ? DoSub(0, Value, Size, false) : DoSub(0, Value, Size, GetFlag(4))};
            SetFlag(0, R.carry);
            SetFlag(4, R.carry);
            SetFlag(3, R.overflow);
            WriteOperand(Operand, R.value, Size);
            if (Op == opcode::NEGX)
            {
                // NEGX：Z 只清不置（与 ADDX/SUBX 同族）
                SetFlag(1, (R.value & Sign) != 0);
                if (R.value != 0)
                {
                    SetFlag(2, false);
                }
            }
            else
            {
                SetNZ(R.value);
            }
        }
        break;
    }
    case opcode::ASR:
    case opcode::ASL:
    case opcode::LSR:
    case opcode::LSL:
    case opcode::ROXR:
    case opcode::ROXL:
    case opcode::ROR:
    case opcode::ROL:
    {
        const auto Bits{Size == InstructionSize::BYTE ? 8u : Size == InstructionSize::WORD ? 16u : 32u};
        if (Instruction.GetMode() != mode::DataRegister)
        {
            // 内存形式：恒1次，只支持字
            auto MemoryValue{Value};
            auto Carry{false};
            switch (Op)
            {
            case opcode::ASR:
            {
                Carry = (MemoryValue & 1) != 0;
                MemoryValue = (MemoryValue >> 1) | (MemoryValue & Sign);
                break;
            }
            case opcode::ASL:
            {
                Carry = (MemoryValue & Sign) != 0;
                MemoryValue = (MemoryValue << 1) & Mask;
                break;
            }
            case opcode::LSR:
            {
                Carry = (MemoryValue & 1) != 0;
                MemoryValue >>= 1;
                break;
            }
            case opcode::LSL:
            {
                Carry = (MemoryValue & Sign) != 0;
                MemoryValue = (MemoryValue << 1) & Mask;
                break;
            }
            case opcode::ROXR:
            {
                const auto X{GetFlag(4) ? 1u : 0u}; // ROX 经 X 循环
                Carry = (MemoryValue & 1) != 0;
                MemoryValue = (MemoryValue >> 1) | (X << (Bits - 1));
                break;
            }
            case opcode::ROXL:
            {
                const auto X{GetFlag(4) ? 1u : 0u}; // ROX 经 X 循环
                Carry = (MemoryValue & Sign) != 0;
                MemoryValue = ((MemoryValue << 1) & Mask) | X;
                break;
            }
            case opcode::ROR:
            {
                Carry = (MemoryValue & 1) != 0;
                MemoryValue = (MemoryValue >> 1) | (Carry ? Sign : 0);
                break;
            }
            default:
            {
                Carry = (MemoryValue & Sign) != 0;
                MemoryValue = ((MemoryValue << 1) & Mask) | (Carry ? 1 : 0);
                break;
            }
            }
            WriteOperand(Operand, MemoryValue, Size);
            SetFlag(0, Carry); // C = 最后移出位（所有移位/循环）
            if (Op != opcode::ROL && Op != opcode::ROR)
            {
                SetFlag(4, Carry); // ROL/ROR 不影响 X
            }
            // ASL：V = 移出位与结果符号不一致（符号在移位中改变）；其余移位/循环 V=0
            SetFlag(3, Op == opcode::ASL && (Carry != ((MemoryValue & Sign) != 0)));
            SetNZ(MemoryValue);
            break;
        }
        // 寄存器形式
        const auto ImmediateCount{(word & 0x20) == 0};
        auto Count{ImmediateCount ? static_cast<std::uint32_t>((word >> 9) & 7) : GetRegister((word >> 9) & 7) & 0x3F};
        if (ImmediateCount && Count == 0)
        {
            Count = 8; // 68000 立即数移位：#8 编码为 0
        }
        const auto Dn{Instruction.GetRegister()}; // 移位目标寄存器 = 低3位
        auto RegisterValue{GetRegister(Dn) & Mask};
        if (Count == 0)
        {
            SetFlag(1, (RegisterValue & Sign) != 0);
            SetFlag(2, RegisterValue == 0);
            SetFlag(3, false);
            // 移位次数为 0：X 不变；C 对 ROX 取 X（硬件实测），其余清零
            SetFlag(0, (Op == opcode::ROXL || Op == opcode::ROXR) ? GetFlag(4) : false);
            break;
        }
        auto Carry{false};
        auto AslOverflow{false}; // ASL：符号在移位过程中改变过 → V=1
        auto XRot{GetFlag(4)};   // ROX 循环内 X 须逐位跟随移出位（不能用未更新的标志位）
        for (std::uint32_t i{0}; i < Count; ++i)
        {
            switch (Op)
            {
            case opcode::ASR:
            {
                Carry = (RegisterValue & 1) != 0;
                RegisterValue = (RegisterValue >> 1) | (RegisterValue & Sign);
                break;
            }
            case opcode::ASL:
            {
                Carry = (RegisterValue & Sign) != 0;
                RegisterValue = (RegisterValue << 1) & Mask;
                if (Carry != ((RegisterValue & Sign) != 0))
                {
                    AslOverflow = true;
                }
                break;
            }
            case opcode::LSR:
            {
                Carry = (RegisterValue & 1) != 0;
                RegisterValue >>= 1;
                break;
            }
            case opcode::LSL:
            {
                Carry = (RegisterValue & Sign) != 0;
                RegisterValue = (RegisterValue << 1) & Mask;
                break;
            }
            case opcode::ROXR:
            {
                Carry = (RegisterValue & 1) != 0;
                RegisterValue = (RegisterValue >> 1) | (XRot ? (Sign) : 0u);
                XRot = Carry;
                break;
            }
            case opcode::ROXL:
            {
                Carry = (RegisterValue & Sign) != 0;
                RegisterValue = ((RegisterValue << 1) & Mask) | (XRot ? 1u : 0u);
                XRot = Carry;
                break;
            }
            case opcode::ROR:
            {
                Carry = (RegisterValue & 1) != 0;
                RegisterValue = (RegisterValue >> 1) | (Carry ? Sign : 0);
                break;
            }
            default:
            {
                Carry = (RegisterValue & Sign) != 0;
                RegisterValue = ((RegisterValue << 1) & Mask) | (Carry ? 1 : 0);
                break;
            }
            }
        }
        if (Op == opcode::ASR && Count > Bits)
        {
            Carry = false; // 68000 实测：ASR 移位次数超过位宽时 C/X=0（原值早已全部移出）
        }
        SetRegister(Dn, (GetRegister(Dn) & ~Mask) | (RegisterValue & Mask));
        SetFlag(0, Carry); // C = 最后移出位（所有移位/循环，含 ROL/ROR）
        if (Op != opcode::ROL && Op != opcode::ROR)
        {
            SetFlag(4, Carry); // ROL/ROR 不影响 X
        }
        SetFlag(1, (RegisterValue & Sign) != 0);
        SetFlag(2, RegisterValue == 0);
        SetFlag(3, Op == opcode::ASL && AslOverflow);
        break;
    }
    case opcode::BTST:
    case opcode::BCHG:
    case opcode::BCLR:
    case opcode::BSET:
    {
        const auto RegisterMode{Operand.GetKind() == kind::REGISTER};
        const auto TargetSize{RegisterMode ? InstructionSize::LONG : InstructionSize::BYTE};
        const auto TargetMask{RegisterMode ? 0xFFFFFFFFu : 0xFFu};
        const auto BitNumber{static_cast<std::uint32_t>((word & 0x0F00) == 0x0800 ? Imm : (GetRegister((word >> 9) & 7) & 0x1F))};
        const auto Bit{BitNumber % (TargetSize == InstructionSize::LONG ? 32u : 8u)};
        const auto Target{RegisterMode ? GetRegister(Operand.GetRegister()) : FetchValue(Operand, TargetSize)}; // 立即数 EA 走 FetchValue
        const auto BitSet{(Target & (1u << Bit)) != 0};
        SetFlag(2, !BitSet);
        if (Op == opcode::BTST)
        {
            break;
        }
        std::uint32_t NewTarget{Target};
        if (Op == opcode::BCHG)
        {
            NewTarget = Target ^ (1u << Bit);
        }
        else if (Op == opcode::BCLR)
        {
            NewTarget = Target & ~(1u << Bit);
        }
        else
        {
            NewTarget = Target | (1u << Bit);
        }
        if (RegisterMode)
        {
            SetRegister(Operand.GetRegister(), NewTarget);
        }
        else
        {
            Memory.write(Operand.GetValue(), NewTarget, TargetSize);
        }
        break;
    }
    case opcode::NBCD:
    {
        const auto R{BcdSub(0, static_cast<std::uint8_t>(Value & 0xFF), GetFlag(4))}; // 入位来自 X
        WriteOperand(Operand, R.value, InstructionSize::BYTE);
        SetFlag(0, R.carry);
        SetFlag(4, R.carry);
        SetFlag(1, (R.value & 0x80) != 0);
        if (R.value != 0) // Z 只清不置
        {
            SetFlag(2, false);
        }
        SetFlag(3, R.overflow);
        break;
    }
    case opcode::MULU:
    case opcode::MULS:
    {
        const auto Dn{static_cast<std::uint8_t>((word >> 9) & 7)};
        std::uint32_t Result{0};
        if (Op == opcode::MULU)
        {
            Result = static_cast<std::uint32_t>(Value & 0xFFFF) * (GetRegister(Dn) & 0xFFFF);
        }
        else
        {
            Result = static_cast<std::uint32_t>(static_cast<std::int32_t>(SignExtend(Value, InstructionSize::WORD)) * static_cast<std::int32_t>(SignExtend(GetRegister(Dn), InstructionSize::WORD)));
        }
        SetRegister(Dn, Result);
        SetFlag(1, (Result & 0x80000000) != 0);
        SetFlag(2, Result == 0);
        SetFlag(3, false);
        SetFlag(0, false);
        break;
    }
    case opcode::DIVU:
    case opcode::DIVS:
    {
        const auto Dn{static_cast<std::uint8_t>((word >> 9) & 7)};
        const auto Divisor{Op == opcode::DIVU ? (Value & 0xFFFF) : static_cast<std::uint32_t>(static_cast<std::int16_t>(SignExtend(Value, InstructionSize::WORD)))};
        if (Divisor == 0)
        {
            // 除零异常（硬件实测）：N/Z/V/C 清零后陷入，保存的 PC = 指令起始地址
            SetFlag(1, false);
            SetFlag(2, false);
            SetFlag(3, false);
            SetFlag(0, false);
            Registers[RegisterIndex::PC] = LastPC;
            HandleException(5);
            break;
        }
        if (Op == opcode::DIVU)
        {
            const auto Dividend{GetRegister(Dn)};
            const auto Quotient{Dividend / Divisor};
            if (Quotient > 0xFFFF)
            {
                // 商溢出：V=1，不陷入；N/Z 保持不变，Dn 不变（硬件实测）
                SetFlag(3, true);
                SetFlag(0, false);
                break;
            }
            const auto Remainder{Dividend % Divisor};
            SetRegister(Dn, (Remainder << 16) | (Quotient & 0xFFFF));
            SetFlag(1, (Quotient & 0x8000) != 0);
            SetFlag(2, Quotient == 0);
            SetFlag(3, false);
            SetFlag(0, false);
        }
        else
        {
            const auto Dividend{static_cast<std::int32_t>(GetRegister(Dn))};
            const auto Quotient{Dividend / static_cast<std::int32_t>(Divisor)};
            if (Quotient > 0x7FFF || Quotient < -0x8000)
            {
                // 商溢出：V=1，不陷入；N/Z 保持不变，Dn 不变（硬件实测）
                SetFlag(3, true);
                SetFlag(0, false);
                break;
            }
            const auto Remainder{Dividend % static_cast<std::int32_t>(Divisor)};
            SetRegister(Dn, (static_cast<std::uint32_t>(Remainder) << 16) | (static_cast<std::uint32_t>(Quotient) & 0xFFFF));
            SetFlag(1, (Quotient & 0x8000) != 0);
            SetFlag(2, Quotient == 0);
            SetFlag(3, false);
            SetFlag(0, false);
        }
        break;
    }
    case opcode::BCC:
    case opcode::BCS:
    case opcode::BEQ:
    case opcode::BNE:
    case opcode::BMI:
    case opcode::BPL:
    case opcode::BVC:
    case opcode::BVS:
    case opcode::BGT:
    case opcode::BGE:
    case opcode::BLT:
    case opcode::BLE:
    case opcode::BHI:
    case opcode::BLS:
    case opcode::BRA:
    case opcode::BSR:
    {
        std::uint32_t Displacement{0};
        if (Size == InstructionSize::BYTE)
        {
            Displacement = SignExtend(static_cast<std::uint32_t>(word & 0xFF), InstructionSize::BYTE);
        }
        else
        {
            Displacement = SignExtend(FetchImmediate(InstructionSize::WORD), InstructionSize::WORD);
            Displacement -= 2; // 68000: 分支位移基准 = 指令地址+2（word1之后），取指后PC=A+4
        }
        const auto Condition{static_cast<std::uint8_t>((word >> 8) & 0xF)};
        const auto Take{Op == opcode::BRA || Op == opcode::BSR || TestCondition(Condition, Registers[RegisterIndex::SR])};
        if (Take)
        {
            if (Op == opcode::BSR)
            {
                Push(Registers[RegisterIndex::PC]); // 返回地址 = 指令末尾（PC 已推进到位移字之后）
            }
            Registers[RegisterIndex::PC] += Displacement;
        }
        break;
    }
    case opcode::DBCC:
    case opcode::DBCS:
    case opcode::DBEQ:
    case opcode::DBNE:
    case opcode::DBMI:
    case opcode::DBPL:
    case opcode::DBVC:
    case opcode::DBVS:
    case opcode::DBGT:
    case opcode::DBGE:
    case opcode::DBLT:
    case opcode::DBLE:
    case opcode::DBHI:
    case opcode::DBLS:
    case opcode::DBT:
    case opcode::DBF:
    {
        const auto Condition{static_cast<std::uint8_t>((word >> 8) & 0xF)};
        const auto Dn{static_cast<std::uint8_t>(word & 7)};
        if (Condition == 0x1) // DBF 恒不跳转
        {
            const auto Low{static_cast<std::uint16_t>(GetRegister(Dn) & 0xFFFF)};
            const auto NewLow{static_cast<std::uint16_t>(Low - 1)};
            SetRegister(Dn, (GetRegister(Dn) & ~0xFFFFu) | NewLow);
            if (NewLow != 0xFFFF)
            {
                const auto Displacement{SignExtend(FetchImmediate(InstructionSize::WORD), InstructionSize::WORD)};
                Registers[RegisterIndex::PC] += Displacement - 2; // 位移基准 = 指令地址+2
            }
            else
            {
                Registers[RegisterIndex::PC] += 2; // 跳过位移字
            }
        }
        else
        {
            if (!TestCondition(Condition, Registers[RegisterIndex::SR]))
            {
                const auto Low{static_cast<std::uint16_t>(GetRegister(Dn) & 0xFFFF)};
                const auto NewLow{static_cast<std::uint16_t>(Low - 1)};
                SetRegister(Dn, (GetRegister(Dn) & ~0xFFFFu) | NewLow);
                const auto Displacement{SignExtend(FetchImmediate(InstructionSize::WORD), InstructionSize::WORD)};
                if (NewLow != 0xFFFF)
                {
                    Registers[RegisterIndex::PC] += Displacement - 2; // 位移基准 = 指令地址+2
                }
            }
            else
            {
                Registers[RegisterIndex::PC] += 2;
            }
        }
        break;
    }
    case opcode::SCC:
    case opcode::SCS:
    case opcode::SEQ:
    case opcode::SNE:
    case opcode::SMI:
    case opcode::SPL:
    case opcode::SVC:
    case opcode::SVS:
    case opcode::SGT:
    case opcode::SGE:
    case opcode::SLT:
    case opcode::SLE:
    case opcode::SHI:
    case opcode::SLS:
    case opcode::ST:
    case opcode::SF:
    {
        const auto Condition{static_cast<std::uint8_t>((word >> 8) & 0xF)};
        const auto Result{TestCondition(Condition, Registers[RegisterIndex::SR]) ? 0xFFu : 0u};
        WriteOperand(Operand, Result, InstructionSize::BYTE);
        break;
    }
    case opcode::JMP:
    {
        Registers[RegisterIndex::PC] = Operand.GetValue();
        break;
    }
    case opcode::JSR:
    {
        // 硬件顺序：先向目标取指（奇地址在此故障，返回地址尚未压栈），再压返回地址
        const auto Target{Operand.GetValue()};
        if ((Target & 1) != 0)
        {
            Registers[RegisterIndex::PC] = Target;
            RaiseAddressError(Target, false, true);
            break;
        }
        Push(Registers[RegisterIndex::PC]);
        Registers[RegisterIndex::PC] = Target;
        break;
    }
    case opcode::RTS:
    {
        Registers[RegisterIndex::PC] = Pop();
        break;
    }
    case opcode::RTR:
    {
        // RTR 帧：CCR(2字节) + PC(4字节)；CCR 仅低 5 位有效
        SetRegister(RegisterIndex::SR, (Registers[RegisterIndex::SR] & 0xFF00) | (Memory.read(GetActiveSP(), InstructionSize::WORD) & 0x1F));
        SetActiveSP(GetActiveSP() + 2);
        Registers[RegisterIndex::PC] = Pop();
        break;
    }
    case opcode::RTD:
    {
        Registers[RegisterIndex::PC] = Pop();
        SetActiveSP(GetActiveSP() + SignExtend(FetchImmediate(InstructionSize::WORD), InstructionSize::WORD));
        break;
    }
    case opcode::RTE:
    {
        // 68000 异常帧：SR(2字节) + PC(4字节)。必须先弹帧再切模式，
        // 否则 SetSR 切到用户模式后 +6 会改到 USP 而不是 SSP。
        const auto Sp{GetActiveSP()};
        const auto Pc{Memory.read(Sp + 2, InstructionSize::LONG)};
        const auto Sr{static_cast<std::uint16_t>(Memory.read(Sp, InstructionSize::WORD))};
        SetActiveSP(Sp + 6);
        SetSR(Sr);
        Registers[RegisterIndex::PC] = Pc;
        break;
    }
    case opcode::TRAP:
    {
        HandleException(32 + (word & 0xF));
        break;
    }
    case opcode::TRAPV:
    {
        if (GetFlag(3))
        {
            HandleException(7);
        }
        break;
    }
    case opcode::CHK:
    {
        const auto Dn{static_cast<std::uint8_t>((word >> 9) & 7)};
        const auto Bound{SignExtend(Value, Size)};
        const auto Test{SignExtend(GetRegister(Dn), Size)};
        const auto SignedTest{static_cast<std::int32_t>(Test)};
        const auto SignedBound{static_cast<std::int32_t>(Bound)};
        // N（硬件实测）：Test<0 → 1；Test>Bound → 0；范围内 → 保持不变
        if (SignedTest < 0)
        {
            SetFlag(1, true);
        }
        else if (SignedTest > SignedBound)
        {
            SetFlag(1, false);
        }
        SetFlag(2, Test == 0);
        SetFlag(3, false);
        SetFlag(0, false);
        if (SignedTest < 0 || SignedTest > SignedBound)
        {
            HandleException(6);
        }
        break;
    }
    case opcode::LINK:
    {
        const auto An{static_cast<std::uint8_t>(word & 7)};
        // 68000 怪癖：LINK A7 压入的是已减 4 的 SP（先减后压，A7 读到新值）
        const auto NewSp{GetActiveSP() - 4};
        Memory.write(NewSp, An == 7 ? NewSp : GetAn(An), InstructionSize::LONG);
        SetActiveSP(NewSp);
        SetAn(An, GetActiveSP());
        SetActiveSP(GetActiveSP() + SignExtend(FetchImmediate(InstructionSize::WORD), InstructionSize::WORD));
        break;
    }
    case opcode::UNLK:
    {
        const auto An{static_cast<std::uint8_t>(word & 7)};
        SetActiveSP(GetAn(An));
        SetAn(An, Pop());
        break;
    }
    case opcode::NOP:
    {
        break;
    }
    case opcode::RESET:
    {
        break; // 无外部设备可复位
    }
    case opcode::STOP:
    {
        SetSR(static_cast<std::uint16_t>(FetchImmediate(InstructionSize::WORD) & 0xFFFF));
        if ((Registers[RegisterIndex::SR] & 0x0700) == 0x0700)
        {
            halted = true; // 中断全部屏蔽：永久停机
        }
        else
        {
            stopped = true; // 等待可唤醒的中断
        }
        break;
    }
    case opcode::TAS:
    {
        const auto Original{static_cast<std::uint8_t>(Value & 0xFF)};
        WriteOperand(Operand, Original | 0x80, InstructionSize::BYTE);
        // 68000 TAS：N 标志反映被测位（原值 bit7），Z 反映原值低 8 位，
        // 然后才把 bit7 置 1 写回（信号量忙等待语义）
        SetFlag(1, (Original & 0x80) != 0);
        SetFlag(2, Original == 0);
        SetFlag(3, false);
        SetFlag(0, false);
        break;
    }
    case opcode::ILLEGAL:
    {
        HandleException(4);
        break;
    }
    default:
    {
        HandleException(4); // 未实现指令按非法处理
        break;
    }
    }
}
