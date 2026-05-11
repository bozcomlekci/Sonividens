#pragma once

#include <cstdint>

namespace sonividens::core {

struct TransportState {
    double song_time_seconds = 0.0;
    double bpm = 120.0;
    std::uint32_t beats_per_bar = 4;
    std::uint32_t subdivisions_per_beat = 4;
};

struct MusicalTick {
    std::uint64_t absolute_subdivision = 0;
    std::uint32_t beat_in_bar = 0;
    std::uint32_t bar_index = 0;
    std::uint32_t subdivision_in_beat = 0;
    double song_time_seconds = 0.0;
    bool is_new_tick = false;
};

class Conductor {
public:
    explicit Conductor(TransportState transport = {});

    void set_transport(TransportState transport);
    void advance(double delta_seconds);
    void correct_to_playback(double playback_time_seconds, double snap_threshold_seconds = 0.100, double correction_gain = 0.15);

    [[nodiscard]] MusicalTick consume_tick();
    [[nodiscard]] MusicalTick current_tick() const;
    [[nodiscard]] double seconds_per_beat() const;
    [[nodiscard]] double seconds_per_subdivision() const;
    [[nodiscard]] double song_time_seconds() const;

private:
    [[nodiscard]] MusicalTick make_tick(bool mark_new_tick) const;

    TransportState transport_ {};
    std::uint64_t emitted_subdivision_ = 0;
    bool first_tick_ = true;
};

} // namespace sonividens::core
