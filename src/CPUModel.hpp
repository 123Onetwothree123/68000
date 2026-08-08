#ifndef CPUMODEL_HPP
#define CPUMODEL_HPP
#include <generated/autoconf.h>
enum class CPUModel
{
    M68000,
    M68010,
    M68020
};
#ifdef CONFIG_CPU_68020
constexpr CPUModel CurrentCPUModel = CPUModel::M68020;
#elif defined(CONFIG_CPU_68010)
constexpr CPUModel CurrentCPUModel = CPUModel::M68010;
#else
constexpr CPUModel CurrentCPUModel = CPUModel::M68000;
#endif
#endif
