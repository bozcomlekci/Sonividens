#include "game/command.hpp"

#include <algorithm>

namespace sonividens::game {

CommandBuffer::CommandBuffer(std::size_t capacity) : capacity_(capacity) {
    entries_.reserve(capacity_);
}

void CommandBuffer::push(Syllable syllable) {
    if (entries_.size() == capacity_) {
        entries_.erase(entries_.begin());
    }
    entries_.push_back(syllable);
}

std::span<const Syllable> CommandBuffer::data() const {
    return entries_;
}

void CommandMatcher::add_pattern(CommandPattern pattern) {
    patterns_.push_back(std::move(pattern));
}

std::optional<std::string> CommandMatcher::match(const CommandBuffer& buffer) const {
    const auto input = buffer.data();

    for (const auto& pattern : patterns_) {
        if (input.size() < pattern.sequence.size()) {
            continue;
        }

        const auto begin = input.end() - static_cast<std::ptrdiff_t>(pattern.sequence.size());
        if (std::equal(begin, input.end(), pattern.sequence.begin(), pattern.sequence.end())) {
            return pattern.name;
        }
    }

    return std::nullopt;
}

const char* to_string(Syllable syllable) {
    switch (syllable) {
        case Syllable::Pata:  return "PATA";
        case Syllable::Pon:   return "PON";
        case Syllable::Don:   return "DON";
        case Syllable::Chaka: return "CHAKA";
    }
    return "?";
}

} // namespace sonividens::game
