#pragma once

#include <cstdint>

namespace m6 {
enum class Direction { Stopped, Opening, Closing };
enum class Endpoint { Unknown, Neither, Open, Closed, Contradictory };

struct LimitFrame {
    bool available;
    bool valid;
    bool openLevel;
    bool closedLevel;
};

struct LimitSnapshot {
    bool available;
    bool valid;
    bool fresh;
    bool rawOpen;
    bool rawClosed;
    bool debounced;
    Endpoint endpoint;
};

struct LightFrame {
    bool available;
    bool valid;
    float lux;
};

struct LightSnapshot {
    bool available;
    bool valid;
    bool fresh;
    float lux;
};

// Permitted logical movement only. No value proves a physical step or position.
struct MotorRequest {
    Direction direction;
    bool energize;
    std::uint32_t stepIntervalMs;
    std::uint32_t maxSteps;
};
}  // namespace m6
