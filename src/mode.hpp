#ifndef MODE_HPP
#define MODE_HPP
enum class mode
{
    DataRegister,    // Dn
    AddressRegister, // An
    Indirect,        // (An)
    PostIncrement,   // (An)+
    PreDecrement,    // -(An)
    Displacement,    // d16(An)
    Indexed,         // d8(An,Xn)
    AbsoluteWord,    // (xxx).W
    AbsoluteLong,    // (xxx).L
    PCDisplacement,  // d16(PC)
    PCIndexed,       // d8(PC,Xn)
    Immediate,       // #imm
    Implied,         // 无操作数
    Accumulator,     // 累加器
    CCR,             // 条件码寄存器
    SR,              // 状态寄存器
    USP,             // 用户栈指针
    UNKNOWN
};
#endif
