#pragma once

#include <cstdint>
#include <string>

namespace sonividens::game {

enum class Accuracy {
    Perfect,
    Great,
    Good,
    Miss
};

struct ScoreResult {
    Accuracy accuracy;
    double offset;
};

class ScoreProcessor {
public:
    struct Config {
        double perfect_window = 0.050; // seconds
        double great_window = 0.080;
        double good_window = 0.120;
        std::uint32_t fever_threshold = 10;
    };

    explicit ScoreProcessor(Config config = {});

    ScoreResult process_input(double input_time, double ideal_time);
    void register_command_success();
    void register_miss();

    [[nodiscard]] std::uint32_t combo() const { return combo_; }
    [[nodiscard]] bool is_fever() const { return fever_active_; }
    [[nodiscard]] float fever_progress() const;

private:
    Config config_;
    std::uint32_t combo_ = 0;
    std::uint32_t fever_points_ = 0;
    bool fever_active_ = false;
};

const char* to_string(Accuracy accuracy);

} // namespace sonividens::game
