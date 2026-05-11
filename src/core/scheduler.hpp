#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sonividens::core {

struct ScheduledEvent {
    std::uint64_t subdivision = 0;
    std::string name;
    std::string payload;
};

class EventScheduler {
public:
    void schedule(ScheduledEvent event);
    [[nodiscard]] std::vector<ScheduledEvent> pop_due(std::uint64_t current_subdivision);
    [[nodiscard]] bool empty() const;

private:
    std::vector<ScheduledEvent> events_;
};

} // namespace sonividens::core
