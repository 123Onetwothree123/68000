#ifndef DECODER_HPP
#define DECODER_HPP
#include <cstdint>
#include <array>
#include "instruction.hpp"
#include "DecoderEntry.hpp"
class decoder
{
private:
    static const std::array<DecoderEntry, 277> table;
    static std::uint8_t CountWords(mode MODE, InstructionSize SIZE);

public:
    decoder() = default;
    ~decoder() = default;
    instruction decode(std::uint16_t word) const;
};
#endif
