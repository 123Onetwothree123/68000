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
std::uint8_t BcdAdd(std::uint8_t a, std::uint8_t b, bool &carry)
{
    const auto Lo{(a & 0x0F) + (b & 0x0F) + (carry ? 1 : 0)};
    auto Hi{(a >> 4) + (b >> 4)};
    auto Result{0};
    if (Lo > 9)
    {
        Hi += 1;
        Result |= (Lo - 10) & 0x0F;
    }
    else
    {
        Result |= Lo & 0x0F;
    }
    if (Hi > 9)
    {
        carry = true;
        Result |= (Hi - 10) << 4;
    }
    else
    {
        carry = false;
        Result |= Hi << 4;
    }
    return static_cast<std::uint8_t>(Result);
}
std::uint8_t BcdSub(std::uint8_t a, std::uint8_t b, bool &carry)
{
    auto Lo{static_cast<int>((a & 0x0F) - (b & 0x0F) - (carry ? 1 : 0))};
    auto Hi{static_cast<int>((a >> 4) - (b >> 4))};
    auto Result{0};
    if (Lo < 0)
    {
        Hi -= 1;
        Lo += 10;
    }
    Result |= Lo & 0x0F;
    if (Hi < 0)
    {
        carry = true;
        Hi += 10;
    }
    else
    {
        carry = false;
    }
    Result |= Hi << 4;
    return static_cast<std::uint8_t>(Result);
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
    Registers[RegisterIndex::SR] = value & 0xFFFF;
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
    Execute(Instruction);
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
    SetFlag(13, true); // 监督模式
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
        SetAn(Reg, Address + SizeBytes(Size));
        return operand{kind::ADDRESS, Address, 0};
    }
    case mode::PreDecrement:
    {
        const auto Address{GetAn(Reg) - SizeBytes(Size)};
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
        const auto Index{GetRegister(IndexRegister + (IsAddress ? 8 : 0))};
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
        const auto Index{GetRegister(IndexRegister + (IsAddress ? 8 : 0))};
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
        return Memory.read(Operand.GetValue(), Size);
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
        Memory.write(Operand.GetValue(), value, Size);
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
            const auto Bytes{SizeBytes(Size)};
            const auto Rx{(word >> 9) & 7};
            const auto Ry{word & 7};
            const auto Dest{GetAn(Rx) - Bytes};
            const auto Src{GetAn(Ry) - Bytes};
            SetAn(Rx, Dest);
            SetAn(Ry, Src);
            const auto A{Memory.read(Dest, Size)};
            const auto B{Memory.read(Src, Size)};
            if (Op == opcode::ADDX || Op == opcode::SUBX)
            {
                // X 扩展指令：入位来自 X（不是 C）；Z 只清不置（多精度比较依赖：Z=1 当且仅当所有部分都为 0）
                if (Op == opcode::ADDX)
                {
                    const auto R{DoAdd(A, B, Size, GetFlag(4))};
                    SetFlag(0, R.carry);
                    SetFlag(4, R.carry);
                    SetFlag(3, R.overflow);
                    Memory.write(Dest, R.value, Size);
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
                    Memory.write(Dest, R.value, Size);
                    SetFlag(1, (R.value & Sign) != 0);
                    if (R.value != 0)
                    {
                        SetFlag(2, false);
                    }
                }
            }
            else
            {
                bool carry{GetFlag(4)}; // ABCD/SBCD：入位来自 X；Z 只清不置
                const auto Result{Op == opcode::ABCD ? BcdAdd(B, A, carry) : BcdSub(B, A, carry)};
                Memory.write(Dest, Result, InstructionSize::BYTE);
                SetFlag(0, carry);
                SetFlag(4, carry);
                SetFlag(1, (Result & 0x80) != 0);
                if (Result != 0)
                {
                    SetFlag(2, false);
                }
                SetFlag(3, false);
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
            bool carry{GetFlag(4)};
            const auto Result{Op == opcode::ABCD ? BcdAdd(B, A, carry) : BcdSub(B, A, carry)};
            SetRegister(DestReg, (A & ~0xFFu) | Result);
            SetFlag(0, carry);
            SetFlag(4, carry);
            SetFlag(1, (Result & 0x80) != 0);
            if (Result != 0)
            {
                SetFlag(2, false);
            }
            SetFlag(3, false);
        }
        return;
    }
    if (Op == opcode::CMPM)
    {
        const auto Bytes{SizeBytes(Size)};
        const auto Ax{(word >> 9) & 7};
        const auto Ay{word & 7};
        const auto Dest{GetAn(Ax)};
        const auto Src{GetAn(Ay)};
        SetAn(Ax, Dest + Bytes);
        SetAn(Ay, Src + Bytes);
        const auto R{DoSub(Memory.read(Dest, Size), Memory.read(Src, Size), Size, false)};
        SetFlag(1, (R.value & Sign) != 0);
        SetFlag(2, (R.value & Mask) == 0);
        SetFlag(3, R.overflow);
        SetFlag(0, R.carry); // CMP 设置 C，不修改 X
        return;
    }
    if (Op == opcode::MOVEM)
    {
        const auto List{FetchImmediate(InstructionSize::WORD)};
        const auto Bytes{SizeBytes(Size)};
        const auto ToMemory{(word & 0x0400) == 0}; // 0x48xx=写内存（regs→ea）、0x4Cxx=读内存（ea→regs）
        if (ToMemory)
        {
            auto Address{0u};
            if (Instruction.GetMode() == mode::PreDecrement)
            {
                Address = GetAn(Instruction.GetRegister());
                for (int i{0}; i < 16; ++i)
                {
                    if (List & (1u << i))
                    {
                        Address -= Bytes;
                        const auto Reg{static_cast<std::uint8_t>(15 - i)}; // 压栈：A7 先压（最高地址），D0 最后（最低地址）
                        Memory.write(Address, Reg < 8 ? GetRegister(Reg) : GetAn(static_cast<std::uint8_t>(Reg - 8)), Size);
                    }
                }
                SetAn(Instruction.GetRegister(), Address);
            }
            else
            {
                Address = ResolveAddress(Instruction).GetValue();
                for (int i{0}; i < 16; ++i)
                {
                    if (List & (1u << i))
                    {
                        const auto Reg{static_cast<std::uint8_t>(i)}; // 非压栈：D0 存最低地址（升序）
                        Memory.write(Address, Reg < 8 ? GetRegister(Reg) : GetAn(static_cast<std::uint8_t>(Reg - 8)), Size);
                        Address += Bytes;
                    }
                }
            }
        }
        else
        {
            auto Address{0u};
            if (Instruction.GetMode() == mode::PostIncrement)
            {
                Address = GetAn(Instruction.GetRegister());
                SetAn(Instruction.GetRegister(), Address + Bytes * std::popcount(List));
            }
            else
            {
                Address = ResolveAddress(Instruction).GetValue();
            }
            for (int i{0}; i < 16; ++i)
            {
                if (List & (1u << i))
                {
                    const auto Reg{static_cast<std::uint8_t>(i)}; // 弹栈位图标准：bit i = r_i；最低地址 = 最小寄存器
                    if (Reg < 8)
                    {
                        SetRegister(Reg, Memory.read(Address, Size));
                    }
                    else
                    {
                        SetAn(static_cast<std::uint8_t>(Reg - 8), Memory.read(Address, Size));
                    }
                    Address += Bytes;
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
    if ((word & 0x0800) != 0 && (Op == opcode::BTST || Op == opcode::BCHG || Op == opcode::BCLR || Op == opcode::BSET))
    {
        Imm = FetchImmediate(InstructionSize::BYTE); // 静态位号
    }
    const auto Operand{FetchOperand(Instruction)};
    const auto Value{FetchValue(Operand, Size)};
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
                DestAddress = GetAn(DestReg);
                SetAn(DestReg, DestAddress + SizeBytes(Size));
                break;
            }
            case 4:
            {
                DestAddress = GetAn(DestReg) - SizeBytes(Size);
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
                const auto Index{GetRegister(IndexRegister + (IsAddress ? 8 : 0))};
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
            Memory.write(DestAddress, NewValue, Size);
        }
        if (Op == opcode::MOVE)
        {
            SetFlag(1, (NewValue & Sign) != 0);
            SetFlag(2, NewValue == 0);
            SetFlag(3, false);
            SetFlag(0, false);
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
        WriteOperand(Operand, Registers[RegisterIndex::SR] & 0xFFFF, Size);
        break;
    }
    case opcode::MOVE_TO_CCR:
    {
        SetRegister(RegisterIndex::SR, (Registers[RegisterIndex::SR] & 0xFF00) | (Value & 0xFF));
        break;
    }
    case opcode::MOVE_TO_SR:
    {
        SetRegister(RegisterIndex::SR, Value & 0xFFFF);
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
        const auto NewValue{Size == InstructionSize::WORD ? SignExtend(GetRegister(Reg), InstructionSize::BYTE) : SignExtend(GetRegister(Reg), InstructionSize::WORD)};
        SetRegister(Reg, NewValue);
        SetFlag(1, (NewValue & 0x80000000) != 0);
        SetFlag(2, NewValue == 0);
        SetFlag(3, false);
        SetFlag(0, false);
        break;
    }
    case opcode::EXG:
    {
        const auto Kind{(word >> 6) & 7};
        const auto RegA{static_cast<std::uint8_t>(((word >> 9) & 7) + (Kind == 3 ? 8 : 0))};
        const auto RegB{static_cast<std::uint8_t>((word & 7) + ((Kind == 3 || Kind == 6) ? 8 : 0))};
        const auto Temp{GetRegister(RegA)};
        SetRegister(RegA, GetRegister(RegB));
        SetRegister(RegB, Temp);
        break;
    }
    case opcode::MOVEP:
    {
        const auto Dn{static_cast<std::uint8_t>((word >> 9) & 7)};
        const auto Base{GetRegister((word & 7) + 8) + SignExtend(FetchImmediate(InstructionSize::WORD), InstructionSize::WORD)};
        const auto Bytes{SizeBytes(Size)};
        if ((word & 0x80) == 0) // Dn -> memory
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
            SetRegister(Dn, NewValue);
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
        const auto An{static_cast<std::uint8_t>(((word >> 9) & 7) + 8)};
        const auto B{SignExtend(Value, Size)};
        if (Op == opcode::ADDA)
        {
            SetRegister(An, GetRegister(An) + B);
        }
        else if (Op == opcode::SUBA)
        {
            SetRegister(An, GetRegister(An) - B);
        }
        else
        {
            const auto R{DoSub(GetRegister(An), B, InstructionSize::LONG, false)};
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
            const auto Imm8{static_cast<std::uint8_t>(Imm & 0xFF)};
            if (Op == opcode::ANDI)
            {
                Sr = Instruction.GetMode() == mode::CCR ? (Sr & 0xFF00) | ((Sr & Imm8) & 0xFF) : Sr & (static_cast<std::uint16_t>(Imm) & 0xFFFF);
            }
            else if (Op == opcode::ORI)
            {
                Sr = Instruction.GetMode() == mode::CCR ? (Sr & 0xFF00) | ((Sr | Imm8) & 0xFF) : Sr | (static_cast<std::uint16_t>(Imm) & 0xFFFF);
            }
            else
            {
                Sr = Instruction.GetMode() == mode::CCR ? (Sr & 0xFF00) | ((Sr ^ Imm8) & 0xFF) : Sr ^ (static_cast<std::uint16_t>(Imm) & 0xFFFF);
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
            SetFlag(0, false); // 移位次数为 0：C 清零，X 不变
            break;
        }
        auto Carry{false};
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
                const auto X{GetFlag(4) ? 1u : 0u}; // ROX 经 X 循环
                Carry = (RegisterValue & 1) != 0;
                RegisterValue = (RegisterValue >> 1) | (X << (Bits - 1));
                break;
            }
            case opcode::ROXL:
            {
                const auto X{GetFlag(4) ? 1u : 0u}; // ROX 经 X 循环
                Carry = (RegisterValue & Sign) != 0;
                RegisterValue = ((RegisterValue << 1) & Mask) | X;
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
        SetRegister(Dn, (GetRegister(Dn) & ~Mask) | (RegisterValue & Mask));
        SetFlag(0, Carry); // C = 最后移出位（所有移位/循环，含 ROL/ROR）
        if (Op != opcode::ROL && Op != opcode::ROR)
        {
            SetFlag(4, Carry); // ROL/ROR 不影响 X
        }
        SetFlag(1, (RegisterValue & Sign) != 0);
        SetFlag(2, RegisterValue == 0);
        SetFlag(3, false);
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
        const auto BitNumber{static_cast<std::uint32_t>((word & 0x0800) ? Imm : (GetRegister((word >> 9) & 7) & 0x1F))};
        const auto Bit{BitNumber % (TargetSize == InstructionSize::LONG ? 32u : 8u)};
        const auto Target{RegisterMode ? GetRegister(Operand.GetRegister()) : Memory.read(Operand.GetValue(), TargetSize)};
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
        bool carry{GetFlag(4)}; // 入位来自 X
        const auto Result{BcdSub(0, static_cast<std::uint8_t>(Value & 0xFF), carry)};
        WriteOperand(Operand, Result, InstructionSize::BYTE);
        SetFlag(0, carry);
        SetFlag(4, carry);
        SetFlag(1, (Result & 0x80) != 0);
        if (Result != 0) // Z 只清不置
        {
            SetFlag(2, false);
        }
        SetFlag(3, false);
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
            HandleException(5);
            break;
        }
        if (Op == opcode::DIVU)
        {
            const auto Dividend{GetRegister(Dn)};
            const auto Quotient{Dividend / Divisor};
            if (Quotient > 0xFFFF)
            {
                HandleException(5);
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
                HandleException(5);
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
        Push(Registers[RegisterIndex::PC]);
        Registers[RegisterIndex::PC] = Operand.GetValue();
        break;
    }
    case opcode::RTS:
    {
        Registers[RegisterIndex::PC] = Pop();
        break;
    }
    case opcode::RTR:
    {
        // RTR 帧：CCR(2字节) + PC(4字节)
        SetRegister(RegisterIndex::SR, (Registers[RegisterIndex::SR] & 0xFF00) | (Memory.read(GetActiveSP(), InstructionSize::WORD) & 0xFF));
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
        if ((Test & 0x80000000) != 0 || Test > Bound)
        {
            HandleException(6);
        }
        else
        {
            SetFlag(1, (Test & 0x80000000) != 0);
            SetFlag(2, Test == 0);
        }
        break;
    }
    case opcode::LINK:
    {
        const auto An{static_cast<std::uint8_t>(word & 7)};
        Push(GetAn(An));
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
