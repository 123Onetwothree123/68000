#ifndef INTERACTIVE_HPP
#define INTERACTIVE_HPP

#include "CentralProcessingUnit.hpp"
#include "memory.hpp"
#include "machine/atari/atari_io.hpp"

namespace interactive
{
void RunInteractive(CentralProcessingUnit &CPU, memory &Memory, machine::atari::AtariIo &Io);
}

#endif
