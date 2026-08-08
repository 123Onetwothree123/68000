#include "decoder.hpp"
const std::array<DecoderEntry, 277> decoder::table{{
    {0xFFFF, 0x003C, opcode::ORI, mode::CCR, InstructionSize::WORD, 255, 2, 20},       // orib #bCs
    {0xFFFF, 0x007C, opcode::ORI, mode::SR, InstructionSize::WORD, 255, 2, 20},       // oriw #wSs
    {0xFFFF, 0x023C, opcode::ANDI, mode::CCR, InstructionSize::WORD, 255, 2, 20},       // andib #bCs
    {0xFFFF, 0x027C, opcode::ANDI, mode::SR, InstructionSize::WORD, 255, 2, 20},       // andiw #wSs
    {0xFFFF, 0x0A3C, opcode::EORI, mode::CCR, InstructionSize::WORD, 255, 2, 20},       // eorib #bCs
    {0xFFFF, 0x0A7C, opcode::EORI, mode::SR, InstructionSize::WORD, 255, 2, 20},       // eoriw #wSs
    {0xFFFF, 0x4AFC, opcode::ILLEGAL, mode::Implied, InstructionSize::WORD, 255, 1, 4},       // illegal
    {0xFFFF, 0x4E70, opcode::RESET, mode::Implied, InstructionSize::WORD, 255, 1, 132},       // reset
    {0xFFFF, 0x4E71, opcode::NOP, mode::Implied, InstructionSize::WORD, 255, 1, 4},       // nop
    {0xFFFF, 0x4E72, opcode::STOP, mode::Implied, InstructionSize::WORD, 255, 2, 4},       // stop #w
    {0xFFFF, 0x4E73, opcode::RTE, mode::Implied, InstructionSize::WORD, 255, 1, 20},       // rte
    {0xFFFF, 0x4E75, opcode::RTS, mode::Implied, InstructionSize::WORD, 255, 1, 16},       // rts
    {0xFFFF, 0x4E76, opcode::TRAPV, mode::Implied, InstructionSize::WORD, 255, 1, 4},       // trapv
    {0xFFFF, 0x4E77, opcode::RTR, mode::Implied, InstructionSize::WORD, 255, 1, 20},       // rtr
    {0xFFFF, 0x6000, opcode::BRA, mode::Implied, InstructionSize::WORD, 255, 2, 10},       // braw BW
    {0xFFFF, 0x6100, opcode::BSR, mode::Implied, InstructionSize::WORD, 255, 2, 18},       // bsrw BW
    {0xFFFF, 0x6200, opcode::BHI, mode::Implied, InstructionSize::WORD, 255, 2, 10},       // bhiw BW
    {0xFFFF, 0x6300, opcode::BLS, mode::Implied, InstructionSize::WORD, 255, 2, 10},       // blsw BW
    {0xFFFF, 0x6400, opcode::BCC, mode::Implied, InstructionSize::WORD, 255, 2, 10},       // bccw BW
    {0xFFFF, 0x6500, opcode::BCS, mode::Implied, InstructionSize::WORD, 255, 2, 10},       // bcsw BW
    {0xFFFF, 0x6600, opcode::BNE, mode::Implied, InstructionSize::WORD, 255, 2, 10},       // bnew BW
    {0xFFFF, 0x6700, opcode::BEQ, mode::Implied, InstructionSize::WORD, 255, 2, 10},       // beqw BW
    {0xFFFF, 0x6800, opcode::BVC, mode::Implied, InstructionSize::WORD, 255, 2, 10},       // bvcw BW
    {0xFFFF, 0x6900, opcode::BVS, mode::Implied, InstructionSize::WORD, 255, 2, 10},       // bvsw BW
    {0xFFFF, 0x6A00, opcode::BPL, mode::Implied, InstructionSize::WORD, 255, 2, 10},       // bplw BW
    {0xFFFF, 0x6B00, opcode::BMI, mode::Implied, InstructionSize::WORD, 255, 2, 10},       // bmiw BW
    {0xFFFF, 0x6C00, opcode::BGE, mode::Implied, InstructionSize::WORD, 255, 2, 10},       // bgew BW
    {0xFFFF, 0x6D00, opcode::BLT, mode::Implied, InstructionSize::WORD, 255, 2, 10},       // bltw BW
    {0xFFFF, 0x6E00, opcode::BGT, mode::Implied, InstructionSize::WORD, 255, 2, 10},       // bgtw BW
    {0xFFFF, 0x6F00, opcode::BLE, mode::Implied, InstructionSize::WORD, 255, 2, 10},       // blew BW
    {0xFFF8, 0x4840, opcode::SWAP, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // swap Ds
    {0xFFF8, 0x4880, opcode::EXT, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // extw Ds
    {0xFFF8, 0x48A0, opcode::MOVEM, mode::UNKNOWN, InstructionSize::WORD, 0, 2, 8},       // movemw lw-s
    {0xFFF8, 0x48C0, opcode::EXT, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 4},       // extl Ds
    {0xFFF8, 0x48E0, opcode::MOVEM, mode::UNKNOWN, InstructionSize::LONG, 0, 2, 8},       // moveml lw-s
    {0xFFF8, 0x4E50, opcode::LINK, mode::AddressRegister, InstructionSize::WORD, 0, 2, 16},       // linkw As#w
    {0xFFF8, 0x4E58, opcode::UNLK, mode::AddressRegister, InstructionSize::WORD, 0, 1, 12},       // unlk As
    {0xFFF8, 0x4E60, opcode::MOVE_USP, mode::AddressRegister, InstructionSize::LONG, 0, 1, 4},       // movel AsUd
    {0xFFF8, 0x4E68, opcode::MOVE_USP, mode::AddressRegister, InstructionSize::LONG, 0, 1, 4},       // movel UdAs
    {0xFFF8, 0x50C8, opcode::DBT, mode::DataRegister, InstructionSize::WORD, 0, 2, 12},       // dbt DsBw
    {0xFFF8, 0x51C8, opcode::DBF, mode::DataRegister, InstructionSize::WORD, 0, 2, 12},       // dbf DsBw
    {0xFFF8, 0x52C8, opcode::DBHI, mode::DataRegister, InstructionSize::WORD, 0, 2, 12},       // dbhi DsBw
    {0xFFF8, 0x53C8, opcode::DBLS, mode::DataRegister, InstructionSize::WORD, 0, 2, 12},       // dbls DsBw
    {0xFFF8, 0x54C8, opcode::DBCC, mode::DataRegister, InstructionSize::WORD, 0, 2, 12},       // dbcc DsBw
    {0xFFF8, 0x55C8, opcode::DBCS, mode::DataRegister, InstructionSize::WORD, 0, 2, 12},       // dbcs DsBw
    {0xFFF8, 0x56C8, opcode::DBNE, mode::DataRegister, InstructionSize::WORD, 0, 2, 12},       // dbne DsBw
    {0xFFF8, 0x57C8, opcode::DBEQ, mode::DataRegister, InstructionSize::WORD, 0, 2, 12},       // dbeq DsBw
    {0xFFF8, 0x58C8, opcode::DBVC, mode::DataRegister, InstructionSize::WORD, 0, 2, 12},       // dbvc DsBw
    {0xFFF8, 0x59C8, opcode::DBVS, mode::DataRegister, InstructionSize::WORD, 0, 2, 12},       // dbvs DsBw
    {0xFFF8, 0x5AC8, opcode::DBPL, mode::DataRegister, InstructionSize::WORD, 0, 2, 12},       // dbpl DsBw
    {0xFFF8, 0x5BC8, opcode::DBMI, mode::DataRegister, InstructionSize::WORD, 0, 2, 12},       // dbmi DsBw
    {0xFFF8, 0x5CC8, opcode::DBGE, mode::DataRegister, InstructionSize::WORD, 0, 2, 12},       // dbge DsBw
    {0xFFF8, 0x5DC8, opcode::DBLT, mode::DataRegister, InstructionSize::WORD, 0, 2, 12},       // dblt DsBw
    {0xFFF8, 0x5EC8, opcode::DBGT, mode::DataRegister, InstructionSize::WORD, 0, 2, 12},       // dbgt DsBw
    {0xFFF8, 0x5FC8, opcode::DBLE, mode::DataRegister, InstructionSize::WORD, 0, 2, 12},       // dble DsBw
    {0xFFF0, 0x4E40, opcode::TRAP, mode::Implied, InstructionSize::BYTE, 255, 1, 4},       // trap Ts
    {0xFFC0, 0x0000, opcode::ORI, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // orib #b$s
    {0xFFC0, 0x0040, opcode::ORI, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 8},       // oriw #w$s
    {0xFFC0, 0x0080, opcode::ORI, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 16},       // oril #l$s
    {0xF1F8, 0x0108, opcode::MOVEP, mode::UNKNOWN, InstructionSize::WORD, 0, 2, 16},       // movepw dsDd
    {0xF1F8, 0x0148, opcode::MOVEP, mode::UNKNOWN, InstructionSize::LONG, 0, 2, 24},       // movepl dsDd
    {0xF1F8, 0x0188, opcode::MOVEP, mode::UNKNOWN, InstructionSize::WORD, 0, 2, 16},       // movepw Ddds
    {0xF1F8, 0x01C8, opcode::MOVEP, mode::UNKNOWN, InstructionSize::LONG, 0, 2, 24},       // movepl Ddds
    {0xFFC0, 0x0200, opcode::ANDI, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // andib #b$s
    {0xFFC0, 0x0240, opcode::ANDI, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 8},       // andiw #w$s
    {0xFFC0, 0x0280, opcode::ANDI, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 14},       // andil #l$s
    {0xFFC0, 0x0400, opcode::SUBI, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // subib #b$s
    {0xFFC0, 0x0440, opcode::SUBI, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 8},       // subiw #w$s
    {0xFFC0, 0x0480, opcode::SUBI, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 16},       // subil #l$s
    {0xFFC0, 0x0600, opcode::ADDI, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // addib #b$s
    {0xFFC0, 0x0640, opcode::ADDI, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 8},       // addiw #w$s
    {0xFFC0, 0x0680, opcode::ADDI, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 16},       // addil #l$s
    {0xFFC0, 0x0800, opcode::BTST, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 10},       // btst #b@s
    {0xFFC0, 0x0840, opcode::BCHG, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 12},       // bchg #b$s
    {0xFFC0, 0x0880, opcode::BCLR, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 14},       // bclr #b$s
    {0xFFC0, 0x08C0, opcode::BSET, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 12},       // bset #b$s
    {0xFFC0, 0x0A00, opcode::EORI, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // eorib #b$s
    {0xFFC0, 0x0A40, opcode::EORI, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 8},       // eoriw #w$s
    {0xFFC0, 0x0A80, opcode::EORI, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 16},       // eoril #l$s
    {0xFFC0, 0x0C00, opcode::CMPI, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // cmpib #b$s
    {0xFFC0, 0x0C40, opcode::CMPI, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 8},       // cmpiw #w$s
    {0xFFC0, 0x0C80, opcode::CMPI, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 14},       // cmpil #l$s
    {0xFFC0, 0x4000, opcode::NEGX, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 4},       // negxb $s
    {0xFFC0, 0x4040, opcode::NEGX, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // negxw $s
    {0xFFC0, 0x4080, opcode::NEGX, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 6},       // negxl $s
    {0xFFC0, 0x40C0, opcode::MOVE_FROM_SR, mode::UNKNOWN, InstructionSize::WORD, 0, 2, 6},       // movew Ss$s
    {0xFFC0, 0x4200, opcode::CLR, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 4},       // clrb $s
    {0xFFC0, 0x4240, opcode::CLR, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // clrw $s
    {0xFFC0, 0x4280, opcode::CLR, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 6},       // clrl $s
    {0xFFC0, 0x4400, opcode::NEG, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 4},       // negb $s
    {0xFFC0, 0x4440, opcode::NEG, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // negw $s
    {0xFFC0, 0x4480, opcode::NEG, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 6},       // negl $s
    {0xFFC0, 0x44C0, opcode::MOVE_TO_CCR, mode::UNKNOWN, InstructionSize::WORD, 0, 2, 12},       // movew ;wCd
    {0xFFC0, 0x4600, opcode::NOT, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 4},       // notb $s
    {0xFFC0, 0x4640, opcode::NOT, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // notw $s
    {0xFFC0, 0x4680, opcode::NOT, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 6},       // notl $s
    {0xFFC0, 0x46C0, opcode::MOVE_TO_SR, mode::UNKNOWN, InstructionSize::WORD, 0, 2, 12},       // movew ;wSd
    {0xFFC0, 0x4800, opcode::NBCD, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 6},       // nbcd $s
    {0xFFC0, 0x4840, opcode::PEA, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 4},       // pea !s
    {0xFFC0, 0x4880, opcode::MOVEM, mode::UNKNOWN, InstructionSize::WORD, 0, 2, 4},       // movemw Lw&s
    {0xFFC0, 0x48C0, opcode::MOVEM, mode::UNKNOWN, InstructionSize::LONG, 0, 2, 4},       // moveml Lw&s
    {0xFFC0, 0x4A00, opcode::TST, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 4},       // tstb $b
    {0xFFC0, 0x4A40, opcode::TST, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // tstw $w
    {0xFFC0, 0x4A80, opcode::TST, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 4},       // tstl $l
    {0xFFC0, 0x4AC0, opcode::TAS, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 4},       // tas $s
    {0xFFC0, 0x4C80, opcode::MOVEM, mode::UNKNOWN, InstructionSize::WORD, 0, 2, 12},       // movemw <sLw
    {0xFFC0, 0x4CC0, opcode::MOVEM, mode::UNKNOWN, InstructionSize::LONG, 0, 2, 12},       // moveml <sLw
    {0xFFC0, 0x4E80, opcode::JSR, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 16},       // jsr !s
    {0xFFC0, 0x4EC0, opcode::JMP, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 8},       // jmp !s
    {0xFFC0, 0x50C0, opcode::ST, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // st $s
    {0xFFC0, 0x51C0, opcode::SF, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // sf $s
    {0xFFC0, 0x52C0, opcode::SHI, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // shi $s
    {0xFFC0, 0x53C0, opcode::SLS, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // sls $s
    {0xFFC0, 0x54C0, opcode::SCC, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // scc $s
    {0xFFC0, 0x55C0, opcode::SCS, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // scs $s
    {0xFFC0, 0x56C0, opcode::SNE, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // sne $s
    {0xFFC0, 0x57C0, opcode::SEQ, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // seq $s
    {0xFFC0, 0x58C0, opcode::SVC, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // svc $s
    {0xFFC0, 0x59C0, opcode::SVS, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // svs $s
    {0xFFC0, 0x5AC0, opcode::SPL, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // spl $s
    {0xFFC0, 0x5BC0, opcode::SMI, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // smi $s
    {0xFFC0, 0x5CC0, opcode::SGE, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // sge $s
    {0xFFC0, 0x5DC0, opcode::SLT, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // slt $s
    {0xFFC0, 0x5EC0, opcode::SGT, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // sgt $s
    {0xFFC0, 0x5FC0, opcode::SLE, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // sle $s
    {0xF1F8, 0x8100, opcode::SBCD, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 6},       // sbcd DsDd
    {0xF1F8, 0x8108, opcode::SBCD, mode::PreDecrement, InstructionSize::BYTE, 0, 0, 18},       // sbcd -s-d
    {0xF1F8, 0x9100, opcode::SUBX, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 4},       // subxb DsDd
    {0xF1F8, 0x9108, opcode::SUBX, mode::PreDecrement, InstructionSize::BYTE, 0, 0, 18},       // subxb -s-d
    {0xF1F8, 0x9140, opcode::SUBX, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // subxw DsDd
    {0xF1F8, 0x9148, opcode::SUBX, mode::PreDecrement, InstructionSize::WORD, 0, 0, 18},       // subxw -s-d
    {0xF1F8, 0x9180, opcode::SUBX, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 8},       // subxl DsDd
    {0xF1F8, 0x9188, opcode::SUBX, mode::PreDecrement, InstructionSize::LONG, 0, 0, 30},       // subxl -s-d
    {0xF1F8, 0xB108, opcode::CMPM, mode::PostIncrement, InstructionSize::BYTE, 0, 0, 12},       // cmpmb +s+d
    {0xF1F8, 0xB148, opcode::CMPM, mode::PostIncrement, InstructionSize::WORD, 0, 0, 12},       // cmpmw +s+d
    {0xF1F8, 0xB188, opcode::CMPM, mode::PostIncrement, InstructionSize::LONG, 0, 0, 20},       // cmpml +s+d
    {0xF1F8, 0xC100, opcode::ABCD, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 6},       // abcd DsDd
    {0xF1F8, 0xC108, opcode::ABCD, mode::PreDecrement, InstructionSize::BYTE, 0, 0, 18},       // abcd -s-d
    {0xF1F8, 0xC140, opcode::EXG, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 6},       // exg DdDs
    {0xF1F8, 0xC148, opcode::EXG, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 6},       // exg AdAs
    {0xF1F8, 0xC188, opcode::EXG, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 6},       // exg DdAs
    {0xF1F8, 0xD100, opcode::ADDX, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 4},       // addxb DsDd
    {0xF1F8, 0xD108, opcode::ADDX, mode::PreDecrement, InstructionSize::BYTE, 0, 0, 18},       // addxb -s-d
    {0xF1F8, 0xD140, opcode::ADDX, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // addxw DsDd
    {0xF1F8, 0xD148, opcode::ADDX, mode::PreDecrement, InstructionSize::WORD, 0, 0, 18},       // addxw -s-d
    {0xF1F8, 0xD180, opcode::ADDX, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 8},       // addxl DsDd
    {0xF1F8, 0xD188, opcode::ADDX, mode::PreDecrement, InstructionSize::LONG, 0, 0, 30},       // addxl -s-d
    {0xF1F8, 0xE000, opcode::ASR, mode::DataRegister, InstructionSize::BYTE, 0, 1, 6},       // asrb QdDs
    {0xF1F8, 0xE008, opcode::LSR, mode::DataRegister, InstructionSize::BYTE, 0, 1, 6},       // lsrb QdDs
    {0xF1F8, 0xE010, opcode::ROXR, mode::DataRegister, InstructionSize::BYTE, 0, 1, 6},       // roxrb QdDs
    {0xF1F8, 0xE018, opcode::ROR, mode::DataRegister, InstructionSize::BYTE, 0, 1, 6},       // rorb QdDs
    {0xF1F8, 0xE020, opcode::ASR, mode::DataRegister, InstructionSize::BYTE, 0, 1, 6},       // asrb DdDs
    {0xF1F8, 0xE028, opcode::LSR, mode::DataRegister, InstructionSize::BYTE, 0, 1, 6},       // lsrb DdDs
    {0xF1F8, 0xE030, opcode::ROXR, mode::DataRegister, InstructionSize::BYTE, 0, 1, 6},       // roxrb DdDs
    {0xF1F8, 0xE038, opcode::ROR, mode::DataRegister, InstructionSize::BYTE, 0, 1, 6},       // rorb DdDs
    {0xF1F8, 0xE040, opcode::ASR, mode::DataRegister, InstructionSize::WORD, 0, 1, 6},       // asrw QdDs
    {0xF1F8, 0xE048, opcode::LSR, mode::DataRegister, InstructionSize::WORD, 0, 1, 6},       // lsrw QdDs
    {0xF1F8, 0xE050, opcode::ROXR, mode::DataRegister, InstructionSize::WORD, 0, 1, 6},       // roxrw QdDs
    {0xF1F8, 0xE058, opcode::ROR, mode::DataRegister, InstructionSize::WORD, 0, 1, 6},       // rorw QdDs
    {0xF1F8, 0xE060, opcode::ASR, mode::DataRegister, InstructionSize::WORD, 0, 1, 6},       // asrw DdDs
    {0xF1F8, 0xE068, opcode::LSR, mode::DataRegister, InstructionSize::WORD, 0, 1, 6},       // lsrw DdDs
    {0xF1F8, 0xE070, opcode::ROXR, mode::DataRegister, InstructionSize::WORD, 0, 1, 6},       // roxrw DdDs
    {0xF1F8, 0xE078, opcode::ROR, mode::DataRegister, InstructionSize::WORD, 0, 1, 6},       // rorw DdDs
    {0xF1F8, 0xE080, opcode::ASR, mode::DataRegister, InstructionSize::LONG, 0, 1, 8},       // asrl QdDs
    {0xF1F8, 0xE088, opcode::LSR, mode::DataRegister, InstructionSize::LONG, 0, 1, 8},       // lsrl QdDs
    {0xF1F8, 0xE090, opcode::ROXR, mode::DataRegister, InstructionSize::LONG, 0, 1, 8},       // roxrl QdDs
    {0xF1F8, 0xE098, opcode::ROR, mode::DataRegister, InstructionSize::LONG, 0, 1, 8},       // rorl QdDs
    {0xF1F8, 0xE0A0, opcode::ASR, mode::DataRegister, InstructionSize::LONG, 0, 1, 8},       // asrl DdDs
    {0xF1F8, 0xE0A8, opcode::LSR, mode::DataRegister, InstructionSize::LONG, 0, 1, 8},       // lsrl DdDs
    {0xF1F8, 0xE0B0, opcode::ROXR, mode::DataRegister, InstructionSize::LONG, 0, 1, 8},       // roxrl DdDs
    {0xF1F8, 0xE0B8, opcode::ROR, mode::DataRegister, InstructionSize::LONG, 0, 1, 8},       // rorl DdDs
    {0xFFC0, 0xE0C0, opcode::ASR, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 12},       // asrw ~s
    {0xF1F8, 0xE100, opcode::ASL, mode::DataRegister, InstructionSize::BYTE, 0, 1, 6},       // aslb QdDs
    {0xF1F8, 0xE108, opcode::LSL, mode::DataRegister, InstructionSize::BYTE, 0, 1, 6},       // lslb QdDs
    {0xF1F8, 0xE110, opcode::ROXL, mode::DataRegister, InstructionSize::BYTE, 0, 1, 6},       // roxlb QdDs
    {0xF1F8, 0xE118, opcode::ROL, mode::DataRegister, InstructionSize::BYTE, 0, 1, 6},       // rolb QdDs
    {0xF1F8, 0xE120, opcode::ASL, mode::DataRegister, InstructionSize::BYTE, 0, 1, 6},       // aslb DdDs
    {0xF1F8, 0xE128, opcode::LSL, mode::DataRegister, InstructionSize::BYTE, 0, 1, 6},       // lslb DdDs
    {0xF1F8, 0xE130, opcode::ROXL, mode::DataRegister, InstructionSize::BYTE, 0, 1, 6},       // roxlb DdDs
    {0xF1F8, 0xE138, opcode::ROL, mode::DataRegister, InstructionSize::BYTE, 0, 1, 6},       // rolb DdDs
    {0xF1F8, 0xE140, opcode::ASL, mode::DataRegister, InstructionSize::WORD, 0, 1, 6},       // aslw QdDs
    {0xF1F8, 0xE148, opcode::LSL, mode::DataRegister, InstructionSize::WORD, 0, 1, 6},       // lslw QdDs
    {0xF1F8, 0xE150, opcode::ROXL, mode::DataRegister, InstructionSize::WORD, 0, 1, 6},       // roxlw QdDs
    {0xF1F8, 0xE158, opcode::ROL, mode::DataRegister, InstructionSize::WORD, 0, 1, 6},       // rolw QdDs
    {0xF1F8, 0xE160, opcode::ASL, mode::DataRegister, InstructionSize::WORD, 0, 1, 6},       // aslw DdDs
    {0xF1F8, 0xE168, opcode::LSL, mode::DataRegister, InstructionSize::WORD, 0, 1, 6},       // lslw DdDs
    {0xF1F8, 0xE170, opcode::ROXL, mode::DataRegister, InstructionSize::WORD, 0, 1, 6},       // roxlw DdDs
    {0xF1F8, 0xE178, opcode::ROL, mode::DataRegister, InstructionSize::WORD, 0, 1, 6},       // rolw DdDs
    {0xF1F8, 0xE180, opcode::ASL, mode::DataRegister, InstructionSize::LONG, 0, 1, 8},       // asll QdDs
    {0xF1F8, 0xE188, opcode::LSL, mode::DataRegister, InstructionSize::LONG, 0, 1, 8},       // lsll QdDs
    {0xF1F8, 0xE190, opcode::ROXL, mode::DataRegister, InstructionSize::LONG, 0, 1, 8},       // roxll QdDs
    {0xF1F8, 0xE198, opcode::ROL, mode::DataRegister, InstructionSize::LONG, 0, 1, 8},       // roll QdDs
    {0xF1F8, 0xE1A0, opcode::ASL, mode::DataRegister, InstructionSize::LONG, 0, 1, 8},       // asll DdDs
    {0xF1F8, 0xE1A8, opcode::LSL, mode::DataRegister, InstructionSize::LONG, 0, 1, 8},       // lsll DdDs
    {0xF1F8, 0xE1B0, opcode::ROXL, mode::DataRegister, InstructionSize::LONG, 0, 1, 8},       // roxll DdDs
    {0xF1F8, 0xE1B8, opcode::ROL, mode::DataRegister, InstructionSize::LONG, 0, 1, 8},       // roll DdDs
    {0xFFC0, 0xE1C0, opcode::ASL, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 12},       // aslw ~s
    {0xFFC0, 0xE2C0, opcode::LSR, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 12},       // lsrw ~s
    {0xFFC0, 0xE3C0, opcode::LSL, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 12},       // lslw ~s
    {0xFFC0, 0xE4C0, opcode::ROXR, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 12},       // roxrw ~s
    {0xFFC0, 0xE5C0, opcode::ROXL, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 12},       // roxlw ~s
    {0xFFC0, 0xE6C0, opcode::ROR, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 12},       // rorw ~s
    {0xFFC0, 0xE7C0, opcode::ROL, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 12},       // rolw ~s
    {0xFF00, 0x6000, opcode::BRA, mode::Implied, InstructionSize::BYTE, 255, 1, 10},       // bras BB
    {0xFF00, 0x6100, opcode::BSR, mode::Implied, InstructionSize::BYTE, 255, 1, 18},       // bsrs BB
    {0xFF00, 0x6200, opcode::BHI, mode::Implied, InstructionSize::BYTE, 255, 1, 10},       // bhis BB
    {0xFF00, 0x6300, opcode::BLS, mode::Implied, InstructionSize::BYTE, 255, 1, 10},       // blss BB
    {0xFF00, 0x6400, opcode::BCC, mode::Implied, InstructionSize::BYTE, 255, 1, 10},       // bccs BB
    {0xFF00, 0x6500, opcode::BCS, mode::Implied, InstructionSize::BYTE, 255, 1, 10},       // bcss BB
    {0xFF00, 0x6600, opcode::BNE, mode::Implied, InstructionSize::BYTE, 255, 1, 10},       // bnes BB
    {0xFF00, 0x6700, opcode::BEQ, mode::Implied, InstructionSize::BYTE, 255, 1, 10},       // beqs BB
    {0xFF00, 0x6800, opcode::BVC, mode::Implied, InstructionSize::BYTE, 255, 1, 10},       // bvcs BB
    {0xFF00, 0x6900, opcode::BVS, mode::Implied, InstructionSize::BYTE, 255, 1, 10},       // bvss BB
    {0xFF00, 0x6A00, opcode::BPL, mode::Implied, InstructionSize::BYTE, 255, 1, 10},       // bpls BB
    {0xFF00, 0x6B00, opcode::BMI, mode::Implied, InstructionSize::BYTE, 255, 1, 10},       // bmis BB
    {0xFF00, 0x6C00, opcode::BGE, mode::Implied, InstructionSize::BYTE, 255, 1, 10},       // bges BB
    {0xFF00, 0x6D00, opcode::BLT, mode::Implied, InstructionSize::BYTE, 255, 1, 10},       // blts BB
    {0xFF00, 0x6E00, opcode::BGT, mode::Implied, InstructionSize::BYTE, 255, 1, 10},       // bgts BB
    {0xFF00, 0x6F00, opcode::BLE, mode::Implied, InstructionSize::BYTE, 255, 1, 10},       // bles BB
    {0xF1C0, 0x0100, opcode::BTST, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 6},       // btst Dd;b
    {0xF1C0, 0x0140, opcode::BCHG, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // bchg Dd$s
    {0xF1C0, 0x0180, opcode::BCLR, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 10},       // bclr Dd$s
    {0xF1C0, 0x01C0, opcode::BSET, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 8},       // bset Dd$s
    {0xF1C0, 0x2040, opcode::MOVEA, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 4},       // moveal *lAd
    {0xF1C0, 0x3040, opcode::MOVEA, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // moveaw *wAd
    {0xF1C0, 0x4180, opcode::CHK, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 10},       // chkw ;wDd
    {0xF1C0, 0x41C0, opcode::LEA, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 4},       // lea !sAd
    {0xF1C0, 0x5000, opcode::ADDQ, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 4},       // addqb Qd$b
    {0xF1C0, 0x5040, opcode::ADDQ, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // addqw Qd%w
    {0xF1C0, 0x5080, opcode::ADDQ, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 8},       // addql Qd%l
    {0xF1C0, 0x5100, opcode::SUBQ, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 4},       // subqb Qd%s
    {0xF1C0, 0x5140, opcode::SUBQ, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // subqw Qd%s
    {0xF1C0, 0x5180, opcode::SUBQ, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 8},       // subql Qd%s
    {0xF1C0, 0x8000, opcode::OR, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 4},       // orb ;bDd
    {0xF1C0, 0x8040, opcode::OR, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // orw ;wDd
    {0xF1C0, 0x8080, opcode::OR, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 6},       // orl ;lDd
    {0xF1C0, 0x80C0, opcode::DIVU, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 140},       // divuw ;wDd
    {0xF1C0, 0x8100, opcode::OR, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 6},       // orb Dd~s
    {0xF1C0, 0x8140, opcode::OR, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 8},       // orw Dd~s
    {0xF1C0, 0x8180, opcode::OR, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 12},       // orl Dd~s
    {0xF1C0, 0x81C0, opcode::DIVS, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 158},       // divsw ;wDd
    {0xF1C0, 0x9000, opcode::SUB, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 4},       // subb ;bDd
    {0xF1C0, 0x9040, opcode::SUB, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // subw *wDd
    {0xF1C0, 0x9080, opcode::SUB, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 6},       // subl *lDd
    {0xF1C0, 0x90C0, opcode::SUBA, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 8},       // subaw *wAd
    {0xF1C0, 0x9100, opcode::SUB, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 4},       // subb Dd~s
    {0xF1C0, 0x9140, opcode::SUB, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // subw Dd~s
    {0xF1C0, 0x9180, opcode::SUB, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 8},       // subl Dd~s
    {0xF1C0, 0x91C0, opcode::SUBA, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 6},       // subal *lAd
    {0xF1C0, 0xB000, opcode::CMP, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 4},       // cmpb ;bDd
    {0xF1C0, 0xB040, opcode::CMP, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // cmpw *wDd
    {0xF1C0, 0xB080, opcode::CMP, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 6},       // cmpl *lDd
    {0xF1C0, 0xB0C0, opcode::CMPA, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 6},       // cmpaw *wAd
    {0xF1C0, 0xB100, opcode::EOR, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 4},       // eorb Dd$s
    {0xF1C0, 0xB140, opcode::EOR, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // eorw Dd$s
    {0xF1C0, 0xB180, opcode::EOR, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 8},       // eorl Dd$s
    {0xF1C0, 0xB1C0, opcode::CMPA, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 6},       // cmpal *lAd
    {0xF1C0, 0xC000, opcode::AND, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 4},       // andb ;bDd
    {0xF1C0, 0xC040, opcode::AND, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // andw ;wDd
    {0xF1C0, 0xC080, opcode::AND, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 6},       // andl ;lDd
    {0xF1C0, 0xC0C0, opcode::MULU, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 38},       // muluw ;wDd
    {0xF1C0, 0xC100, opcode::AND, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 6},       // andb Dd~b
    {0xF1C0, 0xC140, opcode::AND, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 6},       // andw Dd~w
    {0xF1C0, 0xC180, opcode::AND, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 6},       // andl Dd~l
    {0xF1C0, 0xC1C0, opcode::MULS, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 38},       // mulsw ;wDd
    {0xF1C0, 0xD000, opcode::ADD, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 4},       // addb ;bDd
    {0xF1C0, 0xD040, opcode::ADD, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // addw *wDd
    {0xF1C0, 0xD080, opcode::ADD, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 6},       // addl *lDd
    {0xF1C0, 0xD0C0, opcode::ADDA, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 8},       // addaw *wAd
    {0xF1C0, 0xD100, opcode::ADD, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 4},       // addb Dd~b
    {0xF1C0, 0xD140, opcode::ADD, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // addw Dd~w
    {0xF1C0, 0xD180, opcode::ADD, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 8},       // addl Dd~l
    {0xF1C0, 0xD1C0, opcode::ADDA, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 6},       // addal *lAd
    {0xF100, 0x7000, opcode::MOVEQ, mode::DataRegister, InstructionSize::LONG, 9, 1, 4},       // moveq MsDd
    {0xF000, 0x1000, opcode::MOVE, mode::UNKNOWN, InstructionSize::BYTE, 0, 0, 4},       // moveb ;b$d
    {0xF000, 0x2000, opcode::MOVE, mode::UNKNOWN, InstructionSize::LONG, 0, 0, 4},       // movel *l%d
    {0xF000, 0x3000, opcode::MOVE, mode::UNKNOWN, InstructionSize::WORD, 0, 0, 4},       // movew *w%d
}};

std::uint8_t decoder::CountWords(mode MODE, InstructionSize SIZE)
{
    switch (MODE)
    {
    case mode::Displacement:
    case mode::Indexed:
    case mode::AbsoluteWord:
    case mode::PCDisplacement:
    case mode::PCIndexed:
    {
        return 2;
    }
    case mode::AbsoluteLong:
    {
        return 3;
    }
    case mode::Immediate:
    {
        return SIZE == InstructionSize::LONG ? 3 : 2;
    }
    default:
    {
        return 1;
    }
    }
}
instruction decoder::decode(std::uint16_t word) const
{
    for (const auto &entry : table)
    {
        if ((word & entry.mask) != entry.match)
        {
            continue;
        }
        mode MODE{entry.MODE};
        std::uint8_t REG{0};
        if (entry.MODE == mode::UNKNOWN)
        {
            std::uint8_t field{static_cast<std::uint8_t>((word >> 3) & 7)};
            std::uint8_t reg{static_cast<std::uint8_t>(word & 7)};
            switch (field)
            {
            case 0:
            {
                MODE = mode::DataRegister;
                break;
            }
            case 1:
            {
                MODE = mode::AddressRegister;
                break;
            }
            case 2:
            {
                MODE = mode::Indirect;
                break;
            }
            case 3:
            {
                MODE = mode::PostIncrement;
                break;
            }
            case 4:
            {
                MODE = mode::PreDecrement;
                break;
            }
            case 5:
            {
                MODE = mode::Displacement;
                break;
            }
            case 6:
            {
                MODE = mode::Indexed;
                break;
            }
            case 7:
            {
                switch (reg)
                {
                case 0:
                {
                    MODE = mode::AbsoluteWord;
                    break;
                }
                case 1:
                {
                    MODE = mode::AbsoluteLong;
                    break;
                }
                case 2:
                {
                    MODE = mode::PCDisplacement;
                    break;
                }
                case 3:
                {
                    MODE = mode::PCIndexed;
                    break;
                }
                case 4:
                {
                    MODE = mode::Immediate;
                    break;
                }
                default:
                {
                    break;
                }
                }
                break;
            }
            }
            REG = reg;
        }
        else
        {
            switch (entry.reg_pos)
            {
            case 0:
            {
                REG = static_cast<std::uint8_t>(word & 7);
                break;
            }
            case 9:
            {
                REG = static_cast<std::uint8_t>((word >> 9) & 7);
                break;
            }
            default:
            {
                break;
            }
            }
        }
        std::uint8_t words{entry.words};
        if (words == 0)
        {
            words = CountWords(MODE, entry.SIZE);
            switch (entry.OP)
            {
            case opcode::ANDI:
            case opcode::ORI:
            case opcode::EORI:
            case opcode::SUBI:
            case opcode::ADDI:
            case opcode::CMPI:
            {
                words += entry.SIZE == InstructionSize::LONG ? 2 : 1;
                break;
            }
            default:
            {
                break;
            }
            }
        }
        return instruction(entry.OP, MODE, entry.SIZE, REG, words, entry.cycles, word);
    }
    return instruction(opcode::UNKNOWN, mode::UNKNOWN, InstructionSize::WORD, 0, 1, 4, word);
}
