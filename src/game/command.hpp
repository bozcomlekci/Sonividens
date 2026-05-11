#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace sonividens::game {

enum class Syllable : std::uint8_t {
    Pata,
    Pon,
    Don,
    Chaka
};

struct CommandPattern {
    std::string name;
    std::vector<Syllable> sequence;
};

class CommandBuffer {
public:
    explicit CommandBuffer(std::size_t capacity = 8);

    void push(Syllable syllable);
    [[nodiscard]] std::span<const Syllable> data() const;

private:
    std::vector<Syllable> entries_;
    std::size_t capacity_ = 0;
};

class CommandMatcher {
public:
    void add_pattern(CommandPattern pattern);
    [[nodiscard]] std::optional<std::string> match(const CommandBuffer& buffer) const;

private:
    std::vector<CommandPattern> patterns_;
};

const char* to_string(Syllable syllable);

} // namespace sonividens::game
