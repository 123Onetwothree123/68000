#include <format>
#include <print>
#include "infoCommand.hpp"
#ifdef CONFIG_WATCHPOINT
#include "../cpu68000_evaluation_context.hpp"
#include "../watchpoint_pool.hpp"
#endif

namespace
{
    void PrintRegisters(CentralProcessingUnit &CPU)
    {
        std::println("寄存器状态：");
        std::println("  PC = 0x{:08x}", CPU.GetRegisterPC());
        std::println("  SR = 0x{:04x}（T={} S={} M={} IPL={} X={} N={} Z={} V={} C={}）",
                     CPU.GetSR(),
                     (CPU.GetSR() & 0x8000) ? 1 : 0,
                     (CPU.GetSR() & 0x2000) ? 1 : 0,
                     (CPU.GetSR() & 0x1000) ? 1 : 0,
                     (CPU.GetSR() >> 8) & 7,
                     (CPU.GetSR() & 0x0010) ? 1 : 0,
                     (CPU.GetSR() & 0x0008) ? 1 : 0,
                     (CPU.GetSR() & 0x0004) ? 1 : 0,
                     (CPU.GetSR() & 0x0002) ? 1 : 0,
                     (CPU.GetSR() & 0x0001) ? 1 : 0);
        for (std::size_t i{0}; i < 8; ++i)
        {
            std::println("  D{} = 0x{:08x}", i, CPU.GetRegister(i));
        }
        for (std::size_t i{0}; i < 8; ++i)
        {
            std::println("  A{} = 0x{:08x}", i, CPU.GetRegister(i + 8));
        }
        std::println("  USP = 0x{:08x}", CPU.GetRegister(USP));
        std::println("  SSP = 0x{:08x}", CPU.GetRegister(SSP));
    }
}

std::string_view infoCommand::name() const noexcept
{
    return "info";
}
SDBCommandUsageList infoCommand::usage() const noexcept
{
    static const SDBCommandUsage entries[]{
        {"r", "打印寄存器"},
#ifdef CONFIG_WATCHPOINT
        {"w", "打印监视点状态"},
#endif
    };
    return {entries, entries + std::size(entries)};
}
SDBCommandResult infoCommand::execute(SDBCommandContext &context, std::string_view args)
{
    if (args == "r")
    {
        PrintRegisters(context.GetCPU());
        return SDBCommandResult::Continue;
    }
#ifdef CONFIG_WATCHPOINT
    if (args == "w")
    {
        CPU68000EvaluationContext EvalContext{context.GetCPU(), context.GetMemory()};
        GetGlobalWatchpointPool().PrintAllWatchpoints(EvalContext);
        return SDBCommandResult::Continue;
    }
#endif
    std::println("用法：info r 或 info w");
    return SDBCommandResult::Continue;
}
