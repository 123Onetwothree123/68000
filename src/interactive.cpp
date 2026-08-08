#include "interactive.hpp"

#include <unistd.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <print>
#include <algorithm>

#ifdef CONFIG_UART
#include "peripheral/uart/uart.hpp"
#endif

namespace interactive
{

// ===== ST 键盘扫描码（make / break） =====
// make 为按下码，break = make | 0x80

// 普通字符（ASCII → make 扫描码）
static std::uint8_t AsciiMake(char c)
{
    switch (c)
    {
    case '\r': case '\n': return 0x1C; // Enter
    case ' ': return 0x39;             // Space
    case '\b': return 0x0E;            // Backspace
    case '\t': return 0x0D;            // Tab
    case 0x1B: return 0x01;            // Esc
    case '0': return 0x0B;
    case '1': return 0x02;
    case '2': return 0x03;
    case '3': return 0x04;
    case '4': return 0x05;
    case '5': return 0x06;
    case '6': return 0x07;
    case '7': return 0x08;
    case '8': return 0x09;
    case '9': return 0x0A;
    case '-': return 0x0C;
    case '=': return 0x0D;
    case '[': return 0x1A;
    case ']': return 0x1B;
    case ';': return 0x27;
    case '\'': return 0x28;
    case '`': return 0x29;
    case '\\': return 0x2B;
    case ',': return 0x33;
    case '.': return 0x34;
    case '/': return 0x35;
    default: break;
    }
    if (c >= 'a' && c <= 'z')
    {
        static const std::uint8_t Letter[26] = {
            0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
            0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C};
        return Letter[c - 'a'];
    }
    if (c >= 'A' && c <= 'Z')
    {
        static const std::uint8_t Letter[26] = {
            0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
            0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C};
        return Letter[c - 'A'];
    }
    // Shift+数字的标点
    switch (c)
    {
    case '!': return 0x02;
    case '@': return 0x03;
    case '#': return 0x04;
    case '$': return 0x05;
    case '%': return 0x06;
    case '^': return 0x07;
    case '&': return 0x08;
    case '*': return 0x09;
    case '(': return 0x0A;
    case ')': return 0x0B;
    case '_': return 0x0C;
    case '+': return 0x0D;
    case '{': return 0x1A;
    case '}': return 0x1B;
    case ':': return 0x27;
    case '"': return 0x28;
    case '~': return 0x29;
    case '|': return 0x2B;
    case '<': return 0x33;
    case '>': return 0x34;
    case '?': return 0x35;
    default: break;
    }
    return 0;
}

static bool NeedsShift(char c)
{
    if (c >= 'A' && c <= 'Z')
        return true;
    switch (c)
    {
    case '!': case '@': case '#': case '$': case '%': case '^': case '&': case '*':
    case '(': case ')': case '_': case '+': case '{': case '}': case ':': case '"':
    case '~': case '|': case '<': case '>': case '?':
        return true;
    default:
        return false;
    }
}

// 注入一个键（make + break）
static void InjectKey(machine::atari::AtariIo &Io, std::uint8_t make, bool shift)
{
    if (shift)
    {
        Io.InjectIkbdByte(0x2A); // Shift 按下
        Io.InjectIkbdByte(make);
        Io.InjectIkbdByte(0xAA); // Shift 松开
    }
    else
    {
        Io.InjectIkbdByte(make);
        Io.InjectIkbdByte(make | 0x80);
    }
}

// 从 stdin 读一个字节（非阻塞；管道里暂无数据时会阻塞，所以先 select 探一下）
static int ReadStdinByte()
{
    fd_set Fds;
    FD_ZERO(&Fds);
    FD_SET(STDIN_FILENO, &Fds);
    timeval Timeout{0, 0};
    if (::select(STDIN_FILENO + 1, &Fds, nullptr, nullptr, &Timeout) <= 0)
    {
        return -1;
    }
    std::uint8_t b;
    const auto n{::read(STDIN_FILENO, &b, 1)};
    return n == 1 ? static_cast<int>(b) : -1;
}

// 方向键（ESC [ A/B/C/D）
static void InjectArrow(machine::atari::AtariIo &Io, char code)
{
    std::uint8_t make = 0;
    switch (code)
    {
    case 'A': make = 0x48; break; // 上
    case 'B': make = 0x50; break; // 下
    case 'C': make = 0x4D; break; // 右
    case 'D': make = 0x4B; break; // 左
    default: return;
    }
    Io.InjectIkbdByte(make);
    Io.InjectIkbdByte(make | 0x80);
}

// 特殊键扫描码
static constexpr std::uint8_t KeyInsert = 0x52; // Insert（EmuTOS 键盘鼠标：Alt+Insert = 左键）
static constexpr std::uint8_t KeyHome = 0x47;   // Home（EmuTOS 键盘鼠标：Alt+Home = 右键）
static constexpr std::uint8_t KeyAlt = 0x38;    // Alternate

// 注入特殊键；alt=true 时用 Alt 按住包住（EmuTOS 的键盘鼠标模拟：Alt+方向=移动指针）
static void InjectSpecial(machine::atari::AtariIo &Io, std::uint8_t make, bool alt)
{
    if (alt)
    {
        Io.InjectIkbdByte(KeyAlt); // Alt 按下
    }
    Io.InjectIkbdByte(make);
    Io.InjectIkbdByte(make | 0x80);
    if (alt)
    {
        Io.InjectIkbdByte(KeyAlt | 0x80); // Alt 松开
    }
}

// 解析一条 CSI 转义序列（ESC [ params final），注入对应按键
// xterm 修饰键编码：";3" = Alt。方向/Insert/Home 支持 Alt 组合
static void HandleCsi(machine::atari::AtariIo &Io)
{
    char seq[8]{};
    int n{0};
    int fin{-1};
    for (int k{0}; k < 7; ++k)
    {
        const auto b{ReadStdinByte()};
        if (b < 0)
        {
            break; // 序列字节还没来齐，丢弃（下一帧也拼不回来，概率极低）
        }
        if ((b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z') || b == '~')
        {
            fin = b;
            break;
        }
        if (n < 7)
        {
            seq[n++] = static_cast<char>(b);
        }
    }
    if (fin < 0)
    {
        return;
    }
    const bool alt{(n >= 2 && seq[n - 1] == '3')}; // 形如 "1;3"：Alt 修饰
    switch (fin)
    {
    case 'A': case 'B': case 'C': case 'D': // 方向键
        if (alt)
        {
            const char code{static_cast<char>(fin)};
            std::uint8_t make{0};
            switch (code)
            {
            case 'A': make = 0x48; break;
            case 'B': make = 0x50; break;
            case 'C': make = 0x4D; break;
            case 'D': make = 0x4B; break;
            }
            InjectSpecial(Io, make, true);
        }
        else
        {
            InjectArrow(Io, static_cast<char>(fin));
        }
        break;
    case '~': // ESC [ 2 ~ = Insert；ESC [ 1 ~ / [ 7 ~ = Home
        if (seq[0] == '2')
        {
            InjectSpecial(Io, KeyInsert, alt);
        }
        else if (seq[0] == '1' || seq[0] == '7')
        {
            InjectSpecial(Io, KeyHome, alt);
        }
        break;
    case 'H': // Home（部分终端直接发 ESC [ H）
        InjectSpecial(Io, KeyHome, alt);
        break;
    default:
        break;
    }
}

// ===== mono 640x400 屏幕渲染 =====
static constexpr std::uint32_t VBasAdAddr = 0x44E; // _v_bas_ad（屏幕基址）
static constexpr int ScreenW = 80;   // 字节/行
static constexpr int ScreenH = 400;  // 行

// 每个终端字符合并 8xCellH 个像素。终端够高用 CellH=8（80x50 全屏），
// 否则 CellH=16（80x25，纵向再压缩一半），保证普通 24 行终端也不滚屏。
static int CellH{8};
static int GridRows{ScreenH / 8};

static std::uint32_t GetScreenBase(memory &Mem)
{
    const auto base{Mem.read(VBasAdAddr, InstructionSize::LONG)};
    if (base >= 0x100000 && base < 0xE00000)
    {
        return base;
    }
    return 0xDF8000; // 兜底：16MB RAM 顶部附近
}

static void RenderScreen(memory &Mem)
{
    static std::string Last[(ScreenH / 8) + 1];
    static bool First{true};
    static std::uint32_t LastBase{0};
    const auto Base{GetScreenBase(Mem)};
    if (Base != LastBase)
    {
        First = true; // 屏幕基址变了：强制全量重绘
        LastBase = Base;
    }
    std::printf("\x1b[H"); // 光标归位
    for (int ty{0}; ty < GridRows; ++ty)
    {
        std::string line;
        for (int tx{0}; tx < ScreenW; ++tx)
        {
            int black{0};
            for (int dy{0}; dy < CellH; ++dy)
            {
                const auto row{Mem.read(Base + static_cast<std::uint32_t>((ty * CellH + dy) * ScreenW + tx), InstructionSize::BYTE)};
                for (int bit{7}; bit >= 0; --bit)
                {
                    if (row & (1u << bit))
                    {
                        ++black;
                    }
                }
            }
            // 按白像素密度渲染（ST mono：0=白 1=黑），终端亮背景更接近真实显示器
            const int white{8 * CellH - black};
            const int full{8 * CellH};
            const char *ch{" "};
            if (white >= full * 7 / 8)
            {
                ch = "█";
            }
            else if (white >= full * 5 / 8)
            {
                ch = "▓";
            }
            else if (white >= full * 3 / 8)
            {
                ch = "▒";
            }
            else if (white >= full / 8)
            {
                ch = "░";
            }
            line += ch;
        }
        if (First || line != Last[ty])
        {
            // 只定位、不换行：任何终端高度下都不会滚屏
            std::printf("\x1b[%d;1H%s", ty + 1, line.c_str());
            Last[ty] = line;
        }
    }
    std::printf("\x1b[H"); // 光标停回首位，避免闪在画面中间
    std::fflush(stdout);
    First = false;
}

void RunInteractive(CentralProcessingUnit &CPU, memory &Memory, machine::atari::AtariIo &Io)
{
#ifdef CONFIG_UART
    uart::SetupStdin();
#endif
    // 按终端高度选网格：>=52 行用 80x50，否则 80x25 纵向再压缩；
    // 网格行数不超过终端行数，杜绝滚屏（ioctl 失败按 50 行全量输出，便于重定向分析）
    struct winsize Ws{};
    if (::ioctl(STDOUT_FILENO, TIOCGWINSZ, &Ws) == 0 && Ws.ws_row > 0)
    {
        CellH = (Ws.ws_row >= 52) ? 8 : 16;
        GridRows = ScreenH / CellH;
        if (GridRows > Ws.ws_row)
        {
            GridRows = Ws.ws_row;
        }
    }

    std::printf("\x1b[2J"); // 清屏
    std::printf("交互模式：q/Ctrl-C 退出；键盘 = ST 键盘；Alt+方向键 = 移动鼠标，Alt+Insert/Home = 左/右键；640x400 缩略为 80x%d\r\n", GridRows);
    std::fflush(stdout);

    bool EscSeq{false};
    while (true)
    {
        // 读输入（非阻塞，每帧处理所有已到达按键）
        for (;;)
        {
            const auto c{ReadStdinByte()};
            if (c < 0)
            {
                break;
            }
            if (c == 0x03) // Ctrl-C
            {
                std::printf("\x1b[2J\x1b[H");
                return;
            }
            if (EscSeq)
            {
                if (c == '[')
                {
                    HandleCsi(Io); // 方向/Insert/Home，含 Alt 组合
                }
                EscSeq = false;
                continue;
            }
            if (c == 0x1B)
            {
                EscSeq = true;
                continue;
            }
            if (c == 'q' || c == 'Q')
            {
                std::printf("\x1b[2J\x1b[H");
                return;
            }
            const auto make{AsciiMake(static_cast<char>(c))};
            if (make != 0)
            {
                InjectKey(Io, make, NeedsShift(static_cast<char>(c)));
            }
        }

        // 跑一帧（1 个 VBL 周期 = 20000 条指令）
        for (int i{0}; i < 20000 && !CPU.IsHalted(); ++i)
        {
            CPU.step();
        }
        if (CPU.IsHalted())
        {
            std::printf("\x1b[2J\x1b[H");
            std::println("CPU 停机");
            return;
        }

        RenderScreen(Memory);
    }
}

} // namespace interactive
