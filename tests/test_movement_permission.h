#pragma once
#include "../src/hardware/resource_arbiter.h"
// Explicit synthetic capability for retained pure-controller regression fixtures.
// Production binds the shared ResourceArbiter; default core permission is denied.
class TestMovementPermission final : public hardware::MovementPermission {
  public:
    bool acquireMotion(std::uint32_t) override { return true; }
    bool motionHeld() const override { return true; }
    bool canStartMotion() const override { return true; }
};
inline TestMovementPermission &testMovementPermission() {
    static TestMovementPermission p;
    return p;
}
