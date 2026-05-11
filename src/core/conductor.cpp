#include "core/conductor.hpp"

#include <cmath>

namespace sonividens::core {

Conductor::Conductor(TransportState transport) : transport_(transport) {}

void Conductor::set_transport(TransportState transport) {
    transport_ = transport;
    emitted_subdivision_ = 0;
    first_tick_ = true;
}

void Conductor::advance(double delta_seconds) {
    transport_.song_time_seconds += delta_seconds;
}

void Conductor::correct_to_playback(double playback_time_seconds, double snap_threshold_seconds, double correction_gain) {
    const double error = playback_time_seconds - transport_.song_time_seconds;
    if (std::abs(error) >= snap_threshold_seconds) {
        transport_.song_time_seconds = playback_time_seconds;
        return;
    }
    transport_.song_time_seconds += error * correction_gain;
}

double Conductor::seconds_per_beat() const {
    return 60.0 / transport_.bpm;
}

double Conductor::seconds_per_subdivision() const {
    return seconds_per_beat() / static_cast<double>(transport_.subdivisions_per_beat);
}

double Conductor::song_time_seconds() const {
    return transport_.song_time_seconds;
}

MusicalTick Conductor::make_tick(bool mark_new_tick) const {
    const auto subdivisions_per_bar = transport_.beats_per_bar * transport_.subdivisions_per_beat;
    const auto current_subdivision = static_cast<std::uint64_t>(std::floor(
        transport_.song_time_seconds / seconds_per_subdivision() + 1e-9));

    MusicalTick tick {};
    tick.absolute_subdivision = current_subdivision;
    tick.bar_index = static_cast<std::uint32_t>(current_subdivision / subdivisions_per_bar);
    tick.beat_in_bar = static_cast<std::uint32_t>((current_subdivision / transport_.subdivisions_per_beat) % transport_.beats_per_bar);
    tick.subdivision_in_beat = static_cast<std::uint32_t>(current_subdivision % transport_.subdivisions_per_beat);
    tick.song_time_seconds = transport_.song_time_seconds;
    tick.is_new_tick = mark_new_tick;
    return tick;
}

MusicalTick Conductor::consume_tick() {
    const auto tick = make_tick(first_tick_ || make_tick(false).absolute_subdivision != emitted_subdivision_);
    if (tick.is_new_tick) {
        emitted_subdivision_ = tick.absolute_subdivision;
        first_tick_ = false;
    }
    return tick;
}

MusicalTick Conductor::current_tick() const {
    return make_tick(first_tick_ || make_tick(false).absolute_subdivision != emitted_subdivision_);
}

} // namespace sonividens::core
