// The clock for smooth motion: which moment between the game's last step and the present one a picture shows. It runs evenly, by the time between pictures,
// and is drawn gently toward the game, so that a step arrives shortly before it is needed. It never runs past what the game has done.
#pragma once
#include <algorithm>
#include <cmath>

namespace gfx {
class Pace {
public:
    void step(double arrived, unsigned steps, double rate) {      // the game has finished another step (or a few, undrawn ones among them); ms, steps a second
        const double before = goal, length = std::clamp(steps, 1u, 3u); speed = rate / 1000; goal += length; from = before;
        const double then = place + (arrived - at) * speed, wrong = then - (before - Room);     // above 0: it came too late for comfort
        if (!running || std::fabs(wrong) > 1.5) { place = before; at = arrived; running = true; pull = 0; return; }
        pull = -wrong * (wrong > 0 ? 0.15 : 0.05);      // spread over the next step
    }
    // A picture is about to be drawn. "refresh": the screen's time for a picture in ms if pictures wait for it, else 0.
    double next(double now, double refresh) {
        double dt = now - at; if (refresh > 0) dt = std::max(1.0, std::round(dt / refresh)) * refresh; at = now;
        const double d = std::clamp(dt * speed, 0.0, 1.0); place = std::min(place + d + pull * std::min(d, 1.0), goal); return along();
    }
    double along() const { return std::clamp((place - from) / std::max(goal - from, 1e-6), 0.0, 1.0); }
    bool done() const { return place >= goal - 1e-6; }
    bool nearly(double refresh) const { return place + refresh * speed * 0.5 >= goal; }       // the next picture would hardly show anything new of this step
    void stop() { running = false; }
private:
    static constexpr double Room = 0.12;                // of a step
    double place = 0, goal = 0, from = 0, at = 0, speed = 0.03, pull = 0; bool running = false;
};
}
