#include <print>
#include <cstdlib>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include "memory.hpp"
#include "ProgramLoader.hpp"
#include "CentralProcessingUnit.hpp"
#include "BuiltinImage.hpp"
#ifdef CONFIG_SDB
#include "sdb/sdb.hpp"
#endif
#include "interactive.hpp"
#ifdef CONFIG_UART
#include "peripheral/uart/uart.hpp"
#endif
#include "machine/atari/atari_st.hpp"
#include "peripheral/insn_counter.hpp"

int main(int argc, char const *argv[])
{
    memory MemoryObject;
    if (argc < 2)
    {
        std::println("无参数模式，加载内置镜像");
        BuiltinImage BuiltinImage;
        BuiltinImage.Load(MemoryObject);
    }
    else
    {
        ProgramLoader ProgramLoaderObject;
        std::string extension{std::filesystem::path(argv[1]).extension().string()};
        std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c)
                       { return std::tolower(c); });
        if (extension == ".img")
        {
            // EmuTOS/Atari ST ROM 镜像：ROM 基址 0xE00000（256K），
            // 复位时 MMU 把 ROM 映射到低端，复位向量（SSP/PC）从 0x000000/0x000004 读出
            if (auto result = ProgramLoaderObject.load(argv[1], MemoryObject, 0xE00000))
            {
                for (std::size_t i{0}; i < 0x40000 && i < MemoryObject.size(); ++i)
                {
                    MemoryObject.write(static_cast<std::uint32_t>(i), MemoryObject.read(static_cast<std::uint32_t>(0xE00000 + i), InstructionSize::BYTE), InstructionSize::BYTE);
                }
                std::println("EmuTOS ROM 加载成功: {}", argv[1]);
            }
            else
            {
                std::println("加载失败: {}", result.error());
                return 1;
            }
        }
        else if (auto result = ProgramLoaderObject.load(argv[1], MemoryObject))
        {
            std::println("镜像加载成功: {}", argv[1]);
        }
        else
        {
            std::println("加载失败: {}", result.error());
            return 1;
        }
    }
    CentralProcessingUnit CPU(MemoryObject);
    // 装配整机：Atari ST 芯片组（MFP/IKBD/Shifter/Blitter）+ ROM 只读区
    machine::atari::AtariSt St(MemoryObject);
    CPU.SetMachine(&St);
#ifdef CONFIG_UART
    uart Uart;
    MemoryObject.MapIo(uart::BaseAddress, 2, Uart);
#endif
    insn_counter InsnCounter(CPU);
    MemoryObject.MapIo(insn_counter::BaseAddress, 8, InsnCounter);
    CPU.reset();
    // 周期定时器（RTOS 用，如 GeckOS）：Kconfig IRQ_INTERVAL 默认，IRQ_INTERVAL=<指令数> 环境变量覆盖
    St.SetIrqInterval(CONFIG_IRQ_INTERVAL);
    if (const char *IrqIntervalEnv = std::getenv("IRQ_INTERVAL"))
    {
        St.SetIrqInterval(std::stoull(IrqIntervalEnv));
        // MFP Timer C（200Hz）≈ 4×VBL（50Hz）
        St.SetMfpInterval(std::stoull(IrqIntervalEnv) / 4);
    }
    // IRQ_LEVEL=<1-7> 环境变量覆盖中断优先级（Atari ST VBL = 4）
    if (const char *IrqLevelEnv = std::getenv("IRQ_LEVEL"))
    {
        St.SetIrqLevel(static_cast<std::uint8_t>(std::stoul(IrqLevelEnv)));
    }
    // KEY_INJECT=<指令数>：周期性注入 'A' 键扫描码（供输入等待使用），0 = 关闭
    if (const char *KeyInjectEnv = std::getenv("KEY_INJECT"))
    {
        St.SetKeyInjectInterval(std::stoull(KeyInjectEnv));
    }
#ifdef CONFIG_SDB
    if (std::getenv("INTERACTIVE"))
    {
        interactive::RunInteractive(CPU, MemoryObject, St.GetIo());
        return 0;
    }
    std::println("SDB已启用，进入SDB模式");
    SDB::MainLoop(CPU, MemoryObject);
    return 0;
#endif
#ifdef CONFIG_UART
    uart::SetupStdin(); // SDB 模式由 linenoise 管理终端，这里只接管运行模式
#endif
    std::size_t steps{0};
    while (!CPU.IsHalted())
    {
        CPU.step();
        ++steps;
    }
    std::println("模拟结束，共执行{}条指令", steps);
    BuiltinImage BuiltinImage;
    BuiltinImage.PrintTrapResult(CPU);
    // 特意手动对齐的
    std::println("PC = 0x{:08x}", CPU.GetRegisterPC());
    std::println("D0 = 0x{:08x}", CPU.GetRegister(D0));
    std::println("SSP = 0x{:08x}", CPU.GetRegister(SSP));
    std::println("SR = 0x{:04x}", CPU.GetSR());
    return 0;
}
