#include "core/scheduler.hpp"

#include <algorithm>

namespace sonividens::core {

void EventScheduler::schedule(ScheduledEvent event) {
    events_.push_back(std::move(event));
    std::sort(events_.begin(), events_.end(), [](const ScheduledEvent& a, const ScheduledEvent& b) {
        return a.subdivision < b.subdivision;
    });
}

std::vector<ScheduledEvent> EventScheduler::pop_due(std::uint64_t current_subdivision) {
    auto split = std::find_if(events_.begin(), events_.end(), [current_subdivision](const ScheduledEvent& event) {
        return event.subdivision > current_subdivision;
    });

    std::vector<ScheduledEvent> due(events_.begin(), split);
    events_.erase(events_.begin(), split);
    return due;
}

bool EventScheduler::empty() const {
    return events_.empty();
}

} // namespace sonividens::core
