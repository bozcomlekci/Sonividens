#include "game/scoring.hpp"

#include <cmath>

namespace sonividens::game {

ScoreProcessor::ScoreProcessor(Config config) : config_(config) {}

ScoreResult ScoreProcessor::process_input(double input_time, double ideal_time) {
    const double offset = std::abs(input_time - ideal_time);
    ScoreResult result {Accuracy::Miss, offset};

    if (offset <= config_.perfect_window) {
        result.accuracy = Accuracy::Perfect;
    } else if (offset <= config_.great_window) {
        result.accuracy = Accuracy::Great;
    } else if (offset <= config_.good_window) {
        result.accuracy = Accuracy::Good;
    } else {
        register_miss();
        return result;
    }

    // Success increments points towards fever
    fever_points_ += (result.accuracy == Accuracy::Perfect) ? 2 : 1;
    if (fever_points_ >= config_.fever_threshold * 4) { // Simplified scaling
        fever_active_ = true;
    }

    return result;
}

void ScoreProcessor::register_command_success() {
    combo_++;
}

void ScoreProcessor::register_miss() {
    combo_ = 0;
    fever_points_ = 0;
    fever_active_ = false;
}

float ScoreProcessor::fever_progress() const {
    if (fever_active_) return 1.0f;
    return static_cast<float>(fever_points_) / static_cast<float>(config_.fever_threshold * 4);
}

const char* to_string(Accuracy accuracy) {
    switch (accuracy) {
        case Accuracy::Perfect: return "PERFECT";
        case Accuracy::Great:   return "GREAT";
        case Accuracy::Good:    return "GOOD";
        case Accuracy::Miss:    return "MISS";
    }
    return "?";
}

} // namespace sonividens::game
