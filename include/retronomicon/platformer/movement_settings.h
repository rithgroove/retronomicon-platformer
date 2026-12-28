#pragma once

namespace retronomicon::platformer {

/// The game always advances by this much time, whatever the frame rate.
constexpr float stepSeconds = 1.0f / 60.0f;

/// Every number that decides how movement feels. Units are pixels, seconds and steps.
struct MovementSettings {
    float runSpeed = 200;
    float groundAcceleration = 1600;
    float groundBraking = 2000;
    float airAcceleration = 1200; ///< Also slows the player when no direction is held.

    float gravity = 1600;
    float maxFallSpeed = 600;
    float jumpSpeed = 576;        ///< Reaches about jumpSpeed² / (2 × gravity).
    float earlyReleaseFactor = 0.45f; ///< Share of the upward speed kept when jump is let go.

    float bounceSpeed = 400; ///< After landing on an enemy.

    int coyoteSteps = 5;     ///< A jump still works this many steps after walking off a ledge.
    int jumpBufferSteps = 6; ///< A jump pressed this many steps before landing still works.
    int dropSteps = 9;       ///< One-way tiles are ignored this long when dropping through.
};

} // namespace retronomicon::platformer
