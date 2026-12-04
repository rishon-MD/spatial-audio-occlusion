#include "spatial_audio_occlusion.hpp"
#include <cstdio>

// Simple analytical concrete wall at z = 5.0 extending from x = -10 to x = 0 (open doorway for x > 0)
static bool RaycastCorridor(const sao::Vec3& a, const sao::Vec3& b, sao::RayHit& hit) {
    float dz = b.z - a.z;
    if (std::abs(dz) < 1e-5f) return false;
    float t = (5.0f - a.z) / dz;
    if (t <= 0.0f || t >= 1.0f) return false;

    float ix = a.x + (b.x - a.x) * t;
    float iy = a.y + (b.y - a.y) * t;
    if (ix <= 0.0f && iy >= 0.0f && iy <= 3.0f) {
        hit.distance = (b - a).Length() * t;
        hit.position = {ix, iy, 5.0f};
        hit.normal = {0.0f, 0.0f, -1.0f};
        hit.material = sao::AcousticMaterial::Concrete;
        return true;
    }
    return false;
}

int main() {
    sao::Solver solver;
    sao::SourceState state;
    sao::Vec3 emitter{-1.5f, 1.5f, 8.0f};
    sao::Vec3 right{1.0f, 0.0f, 0.0f};

    std::printf("Stepping listener across doorway edge (x = -1.0 -> +1.0):\n");
    for (int step = 0; step <= 8; ++step) {
        float lx = -1.0f + step * 0.25f;
        sao::Vec3 listener{lx, 1.5f, 2.0f};
        auto res = solver.EvaluateSource(listener, right, emitter, RaycastCorridor, state, 1.0f / 60.0f);
        std::printf("  x=%+5.2f | occ=%.2f | gain=%.2f | LPF=%7.1f Hz\n",
                    lx, res.occlusion, res.gain, res.lowPassCutoffHz);
    }
    return 0;
}
