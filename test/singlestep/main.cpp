// Tom Harte / SingleStepTests 68000 单步测试台
// 用法: singlestep <test.json.gz> [max_fail_log]
// 对每个用例: 装载 initial.ram/寄存器 -> cpu.step() 执行一条指令 -> 比对 final 寄存器与 RAM。
// 不比对 transactions/prefetch（指令级模拟器，非周期级）。
// 内存清理策略: 只清零上一个用例 initial.ram 列出的地址（Harte 数据里 CPU 读写的
// 全部地址都列在 initial.ram/final.ram 中，地址集合一致），避免每用例清 16MB。
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>
#include <zlib.h>

#include "memory.hpp"
#include "CentralProcessingUnit.hpp"
#include "RegisterIndex.hpp"

namespace
{
// ---------- 针对 Harte 测试结构的最小 JSON 解析 ----------
struct JsonParser
{
    const char *p;
    const char *end;

    void SkipWs()
    {
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r'))
        {
            ++p;
        }
    }
    bool Expect(char c)
    {
        SkipWs();
        if (p >= end || *p != c)
        {
            return false;
        }
        ++p;
        return true;
    }
    bool Consume(char c)
    {
        SkipWs();
        if (p < end && *p == c)
        {
            ++p;
            return true;
        }
        return false;
    }
    std::string ParseString()
    {
        std::string s;
        Expect('"');
        while (p < end && *p != '"')
        {
            if (*p == '\\' && p + 1 < end)
            {
                ++p;
            }
            s += *p++;
        }
        ++p; // 收尾引号
        return s;
    }
    std::uint64_t ParseNumber()
    {
        SkipWs();
        bool neg = false;
        if (p < end && *p == '-')
        {
            neg = true;
            ++p;
        }
        std::uint64_t v = 0;
        while (p < end && *p >= '0' && *p <= '9')
        {
            v = v * 10 + static_cast<std::uint64_t>(*p++ - '0');
        }
        return neg ? static_cast<std::uint64_t>(0 - v) : v;
    }
    void SkipValue() // 跳过不关心的值（transactions/prefetch/length 等）
    {
        SkipWs();
        if (p >= end)
        {
            return;
        }
        if (*p == '"')
        {
            ParseString();
            return;
        }
        if (*p == '{')
        {
            ++p;
            while (!Consume('}') && p < end)
            {
                ParseString();
                Expect(':');
                SkipValue();
                Consume(',');
            }
            return;
        }
        if (*p == '[')
        {
            ++p;
            while (!Consume(']') && p < end)
            {
                SkipValue();
                Consume(',');
            }
            return;
        }
        while (p < end && (std::strchr("-+0123456789.eEtruefalsn", *p) != nullptr))
        {
            ++p; // 数字/true/false/null
        }
    }
};

struct CpuState
{
    std::uint32_t d[8]{};
    std::uint32_t a[8]{};
    std::uint32_t usp{0};
    std::uint32_t ssp{0};
    std::uint32_t sr{0};
    std::uint32_t pc{0};
    std::uint16_t prefetch[2]{};
    std::size_t prefetchCount{0};
    std::vector<std::pair<std::uint32_t, std::uint8_t>> ram;
};

void ParseState(JsonParser &js, CpuState &st)
{
    static const char *const names[16] = {"d0", "d1", "d2", "d3", "d4", "d5", "d6", "d7",
                                          "a0", "a1", "a2", "a3", "a4", "a5", "a6", "a7"};
    js.Expect('{');
    while (!js.Consume('}') && js.p < js.end)
    {
        const auto key{js.ParseString()};
        js.Expect(':');
        bool matched = false;
        for (int i = 0; i < 8; ++i)
        {
            if (key == names[i])
            {
                st.d[i] = static_cast<std::uint32_t>(js.ParseNumber());
                matched = true;
                break;
            }
            if (key == names[8 + i])
            {
                st.a[i] = static_cast<std::uint32_t>(js.ParseNumber());
                matched = true;
                break;
            }
        }
        if (!matched)
        {
            if (key == "usp")
            {
                st.usp = static_cast<std::uint32_t>(js.ParseNumber());
            }
            else if (key == "ssp")
            {
                st.ssp = static_cast<std::uint32_t>(js.ParseNumber());
            }
            else if (key == "sr")
            {
                st.sr = static_cast<std::uint32_t>(js.ParseNumber()) & 0xFFFF;
            }
            else if (key == "pc")
            {
                st.pc = static_cast<std::uint32_t>(js.ParseNumber());
            }
            else if (key == "ram")
            {
                js.Expect('[');
                while (!js.Consume(']') && js.p < js.end)
                {
                    js.Expect('[');
                    const auto addr{static_cast<std::uint32_t>(js.ParseNumber())};
                    js.Expect(',');
                    const auto val{static_cast<std::uint8_t>(js.ParseNumber())};
                    js.Expect(']');
                    st.ram.emplace_back(addr, val);
                    js.Consume(',');
                }
            }
            else if (key == "prefetch")
            {
                // 68000 预取队列：指令字在 prefetch[0/1]，不在 ram 列表里，需写入 pc/pc+2
                js.Expect('[');
                while (!js.Consume(']') && js.p < js.end)
                {
                    const auto w{static_cast<std::uint16_t>(js.ParseNumber())};
                    if (st.prefetchCount < 2)
                    {
                        st.prefetch[st.prefetchCount++] = w;
                    }
                    js.Consume(',');
                }
            }
            else
            {
                js.SkipValue();
            }
        }
        js.Consume(',');
    }
}

struct TestCase
{
    std::string name;
    CpuState initial;
    CpuState final;
};

bool ParseTest(JsonParser &js, TestCase &tc)
{
    if (!js.Expect('{'))
    {
        return false;
    }
    while (!js.Consume('}') && js.p < js.end)
    {
        const auto key{js.ParseString()};
        js.Expect(':');
        if (key == "name")
        {
            tc.name = js.ParseString();
        }
        else if (key == "initial")
        {
            ParseState(js, tc.initial);
        }
        else if (key == "final")
        {
            ParseState(js, tc.final);
        }
        else
        {
            js.SkipValue(); // length / transactions
        }
        js.Consume(',');
    }
    return true;
}

std::string ReadGz(const char *path)
{
    gzFile f = gzopen(path, "rb");
    if (f == nullptr)
    {
        std::fprintf(stderr, "无法打开 %s\n", path);
        std::exit(2);
    }
    std::string data;
    char buf[1 << 20];
    int n;
    while ((n = gzread(f, buf, sizeof(buf))) > 0)
    {
        data.append(buf, static_cast<std::size_t>(n));
    }
    gzclose(f);
    return data;
}

const char *const kRegNames[18] = {"d0", "d1", "d2", "d3", "d4", "d5", "d6", "d7",
                                   "a0", "a1", "a2", "a3", "a4", "a5", "a6", "a7", "usp", "ssp"};
} // namespace

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "用法: %s <test.json.gz> [max_fail_log]\n", argv[0]);
        return 2;
    }
    const int maxFailLog = argc > 2 ? std::atoi(argv[2]) : 10;
    const auto text{ReadGz(argv[1])};
    JsonParser js{text.data(), text.data() + text.size()};

    memory mem;
    CentralProcessingUnit cpu(mem);

    std::uint64_t pass = 0, fail = 0, skip = 0;
    std::uint64_t logged = 0;
    std::vector<std::uint32_t> dirty; // 上一个用例写过的 RAM 地址

    js.Expect('[');
    js.SkipWs();
    while (js.p < js.end && *js.p != ']')
    {
        TestCase tc;
        if (!ParseTest(js, tc))
        {
            break;
        }
        // 清上一用例痕迹
        for (const auto addr : dirty)
        {
            mem.WritePhysical(addr, 0);
        }
        dirty.clear();
        // 跳过超出内存地址空间的用例
        bool outOfRange = false;
        for (const auto &[addr, val] : tc.initial.ram)
        {
            if (addr >= mem.size())
            {
                outOfRange = true;
                break;
            }
        }
        if (outOfRange)
        {
            ++skip;
            js.Consume(',');
            js.SkipWs();
            continue;
        }
        for (const auto &[addr, val] : tc.initial.ram)
        {
            mem.WritePhysical(addr, val);
            dirty.push_back(addr);
        }
        // 指令字来自预取队列，写入 pc/pc+2（ram 列表不含它们）
        for (std::size_t i = 0; i < tc.initial.prefetchCount; ++i)
        {
            const auto addr{tc.initial.pc + static_cast<std::uint32_t>(i * 2)};
            mem.WritePhysical(addr, static_cast<std::uint8_t>(tc.initial.prefetch[i] >> 8));
            mem.WritePhysical(addr + 1, static_cast<std::uint8_t>(tc.initial.prefetch[i]));
            dirty.push_back(addr);
            dirty.push_back(addr + 1);
        }
        for (int i = 0; i < 8; ++i)
        {
            cpu.SetRegister(RegisterIndex::D0 + i, tc.initial.d[i]);
            if (i < 7)
            {
                cpu.SetRegister(RegisterIndex::A0 + i, tc.initial.a[i]);
            }
        }
        cpu.SetRegister(RegisterIndex::USP, tc.initial.usp);
        cpu.SetRegister(RegisterIndex::SSP, tc.initial.ssp);
        cpu.SetSR(static_cast<std::uint16_t>(tc.initial.sr));
        // 测试数据里 a7 == 当前活跃栈指针（与 usp/ssp 冗余），以 usp/ssp 为准
        cpu.SetRegister(RegisterIndex::PC, tc.initial.pc);

        cpu.step();

        // 比对 final
        std::string diff;
        auto CheckReg = [&](int idx, std::uint32_t expected, std::uint32_t actual)
        {
            if (expected != actual)
            {
                char b[96];
                std::snprintf(b, sizeof(b), " %s: 期望 %08X 实际 %08X;", kRegNames[idx], expected, actual);
                diff += b;
            }
        };
        for (int i = 0; i < 8; ++i)
        {
            CheckReg(i, tc.final.d[i], cpu.GetRegister(RegisterIndex::D0 + i));
        }
        for (int i = 0; i < 7; ++i)
        {
            CheckReg(8 + i, tc.final.a[i], cpu.GetRegister(RegisterIndex::A0 + i));
        }
        CheckReg(16, tc.final.usp, cpu.GetRegister(RegisterIndex::USP));
        CheckReg(17, tc.final.ssp, cpu.GetRegister(RegisterIndex::SSP));
        if ((tc.final.sr & 0xFFFF) != cpu.GetSR())
        {
            char b[96];
            std::snprintf(b, sizeof(b), " sr: 期望 %04X 实际 %04X;", tc.final.sr & 0xFFFF, cpu.GetSR());
            diff += b;
        }
        if (tc.final.pc != cpu.GetRegister(RegisterIndex::PC))
        {
            char b[96];
            std::snprintf(b, sizeof(b), " pc: 期望 %08X 实际 %08X;", tc.final.pc, cpu.GetRegister(RegisterIndex::PC));
            diff += b;
        }
        for (const auto &[addr, val] : tc.final.ram)
        {
            if (addr >= mem.size())
            {
                continue;
            }
            const auto actual{mem.ReadPhysical(addr)};
            if (actual != val)
            {
                char b[96];
                std::snprintf(b, sizeof(b), " ram[%06X]: 期望 %02X 实际 %02X;", addr, val, actual);
                diff += b;
            }
        }
        if (diff.empty())
        {
            ++pass;
        }
        else
        {
            ++fail;
            if (logged < static_cast<std::uint64_t>(maxFailLog))
            {
                std::printf("FAIL %s:%s\n", tc.name.c_str(), diff.c_str());
                ++logged;
            }
        }
        js.Consume(',');
        js.SkipWs();
    }
    // 从路径提取指令名用于摘要
    const char *base = std::strrchr(argv[1], '/');
    base = base == nullptr ? argv[1] : base + 1;
    std::printf("SUMMARY %s: pass=%llu fail=%llu skip=%llu\n", base,
                static_cast<unsigned long long>(pass), static_cast<unsigned long long>(fail),
                static_cast<unsigned long long>(skip));
    return fail == 0 ? 0 : 1;
}
