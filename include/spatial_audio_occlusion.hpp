// spatial_audio_occlusion.hpp
// Engine-agnostic raycast audio occlusion, diffraction & Sabine RT60 room estimator.
// Made by Rishon — free to use with credit.

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>

namespace sao {

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }

    float LengthSq() const { return x * x + y * y + z * z; }
    float Length() const { return std::sqrt(LengthSq()); }
    Vec3 Normalized() const {
        float len = Length();
        return len > 1e-6f ? (*this * (1.0f / len)) : Vec3{0.0f, 0.0f, 0.0f};
    }
};

enum class AcousticMaterial : uint8_t {
    Air = 0,
    Foliage,
    Glass,
    Drywall,
    Wood,
    Concrete,
    Metal
};

struct MaterialProps {
    float occlusionPerHit;  // 0..1 gain reduction when ray hits this surface
    float minCutoffHz;      // Low-pass cutoff when fully occluded by this material
    float surfaceAbsorption;// Sabine absorption coefficient (0..1) for reverb estimation
};

inline MaterialProps GetMaterialProps(AcousticMaterial mat) {
    switch (mat) {
        case AcousticMaterial::Air:      return {0.00f, 22000.0f, 0.02f};
        case AcousticMaterial::Foliage:  return {0.18f, 9500.0f,  0.35f};
        case AcousticMaterial::Glass:    return {0.48f, 4200.0f,  0.08f};
        case AcousticMaterial::Drywall:  return {0.58f, 2600.0f,  0.14f};
        case AcousticMaterial::Wood:     return {0.62f, 2200.0f,  0.18f};
        case AcousticMaterial::Concrete: return {0.85f, 750.0f,   0.04f};
        case AcousticMaterial::Metal:    return {0.90f, 550.0f,   0.03f};
    }
    return {0.70f, 1500.0f, 0.10f};
}

struct RayHit {
    float            distance = 0.0f;
    Vec3             position{};
    Vec3             normal{};
    AcousticMaterial material = AcousticMaterial::Concrete;
};

// Return true if an obstacle was hit strictly between start and end.
using RaycastFn = std::function<bool(const Vec3& start, const Vec3& end, RayHit& outHit)>;

struct SourceState {
    float smoothedOcclusion = 0.0f;
    float smoothedCutoffHz  = 22000.0f;
    bool  initialized       = false;
};

struct AcousticResult {
    float rawOcclusion     = 0.0f;     // 0 = clear line of sight, 1 = fully blocked
    float occlusion        = 0.0f;     // Temporally smoothed occlusion
    float gain             = 1.0f;     // Suggested linear volume multiplier
    float lowPassCutoffHz  = 22000.0f; // Suggested LPF frequency in Hz
};

struct RoomEstimate {
    float estimatedVolumeM3 = 100.0f;
    float avgAbsorption     = 0.12f;
    float rt60Seconds       = 0.65f;   // Time for reverb tail to drop by 60 dB
    float wetSendGain       = 0.25f;   // Suggested reverb bus send level
};

struct SolverConfig {
    float listenerRadiusMeters = 0.35f; // Ear/head spread for partial doorway peek
    float sourceRadiusMeters   = 0.25f; // Emitter spread for diffraction feel
    float smoothingSpeedHz     = 10.0f; // Exponential smoothing rate
    float maxCutoffHz          = 22000.0f;
    float minOccludedGain      = 0.08f; // Floor so heavy walls stay audible if close
};

class Solver {
public:
    explicit Solver(SolverConfig cfg = {}) : cfg_(cfg) {}

    AcousticResult EvaluateSource(
        const Vec3&      listenerPos,
        const Vec3&      listenerRight,
        const Vec3&      sourcePos,
        const RaycastFn& raycast,
        SourceState&     state,
        float            deltaTimeSec) const
    {
        AcousticResult out;
        Vec3 toSource = sourcePos - listenerPos;
        float dist = toSource.Length();
        if (dist < 0.05f || !raycast) {
            return out;
        }

        Vec3 dir = toSource * (1.0f / dist);
        Vec3 right = listenerRight.Normalized();
        Vec3 worldUp{0.0f, 1.0f, 0.0f};
        Vec3 up{
            dir.y * right.z - dir.z * right.y,
            dir.z * right.x - dir.x * right.z,
            dir.x * right.y - dir.y * right.x
        };
        if (up.LengthSq() < 1e-4f) up = worldUp;
        else up = up.Normalized();

        // 5-ray probe bundle: center + left/right ear + up/down diffraction feelers
        const std::array<Vec3, 5> listenerOffsets = {{
            {0.0f, 0.0f, 0.0f},
            right * cfg_.listenerRadiusMeters,
            right * -cfg_.listenerRadiusMeters,
            up * (cfg_.listenerRadiusMeters * 0.7f),
            up * (-cfg_.listenerRadiusMeters * 0.7f)
        }};
        const std::array<float, 5> weights = {0.36f, 0.18f, 0.18f, 0.14f, 0.14f};

        float weightedOcclusion = 0.0f;
        float weightedCutoff = 0.0f;

        for (size_t i = 0; i < listenerOffsets.size(); ++i) {
            Vec3 pStart = listenerPos + listenerOffsets[i];
            Vec3 pEnd   = sourcePos + listenerOffsets[i] * 0.5f;

            RayHit hit;
            if (raycast(pStart, pEnd, hit)) {
                MaterialProps props = GetMaterialProps(hit.material);
                weightedOcclusion += weights[i] * props.occlusionPerHit;
                weightedCutoff    += weights[i] * props.minCutoffHz;
            } else {
                weightedCutoff    += weights[i] * cfg_.maxCutoffHz;
            }
        }

        out.rawOcclusion = std::clamp(weightedOcclusion, 0.0f, 1.0f);
        float targetCutoff = std::clamp(weightedCutoff, 350.0f, cfg_.maxCutoffHz);

        if (!state.initialized || deltaTimeSec <= 0.0f) {
            state.smoothedOcclusion = out.rawOcclusion;
            state.smoothedCutoffHz  = targetCutoff;
            state.initialized = true;
        } else {
            float alpha = 1.0f - std::exp(-cfg_.smoothingSpeedHz * deltaTimeSec);
            state.smoothedOcclusion += (out.rawOcclusion - state.smoothedOcclusion) * alpha;
            state.smoothedCutoffHz  += (targetCutoff - state.smoothedCutoffHz) * alpha;
        }

        out.occlusion       = state.smoothedOcclusion;
        out.lowPassCutoffHz = state.smoothedCutoffHz;
        out.gain            = std::max(cfg_.minOccludedGain, 1.0f - out.occlusion * 0.85f);
        return out;
    }

    // Casts 14 room rays (6 cardinal + 8 diagonal) around listener to estimate Sabine RT60.
    RoomEstimate EstimateRoomReverb(
        const Vec3&      listenerPos,
        const RaycastFn& raycast,
        float            maxProbeMeters = 35.0f) const
    {
        RoomEstimate est;
        if (!raycast) return est;

        static const std::array<Vec3, 14> dirs = {{
            { 1, 0, 0}, {-1, 0, 0}, { 0, 1, 0}, { 0,-1, 0}, { 0, 0, 1}, { 0, 0,-1},
            { 1, 1, 1}, {-1, 1, 1}, { 1,-1, 1}, {-1,-1, 1},
            { 1, 1,-1}, {-1, 1,-1}, { 1,-1,-1}, {-1,-1,-1}
        }};

        float sumDist = 0.0f;
        float sumAbs  = 0.0f;
        int   hitCount = 0;

        for (const Vec3& d : dirs) {
            Vec3 nd = d.Normalized();
            RayHit hit;
            if (raycast(listenerPos, listenerPos + nd * maxProbeMeters, hit)) {
                sumDist += hit.distance;
                sumAbs  += GetMaterialProps(hit.material).surfaceAbsorption;
                ++hitCount;
            } else {
                // Open sky / outdoor escape absorbs sound completely
                sumDist += maxProbeMeters;
                sumAbs  += 0.95f;
            }
        }

        float enclosure = static_cast<float>(hitCount) / static_cast<float>(dirs.size());
        float meanFreePath = (sumDist / static_cast<float>(dirs.size())) * 1.4f;
        float avgAbs = std::clamp(sumAbs / static_cast<float>(dirs.size()), 0.03f, 0.98f);

        // Approximate room volume & surface area from mean free path (MFP ≈ 4V/S)
        float radius = std::max(1.0f, meanFreePath * 0.75f);
        float volume = (4.0f / 3.0f) * 3.14159265f * radius * radius * radius;
        float surfaceArea = 4.0f * 3.14159265f * radius * radius;

        // Sabine equation: RT60 = 0.161 * V / (S * alpha)
        float rt60 = (0.161f * volume) / std::max(0.1f, surfaceArea * avgAbs);

        est.estimatedVolumeM3 = volume;
        est.avgAbsorption     = avgAbs;
        est.rt60Seconds       = std::clamp(rt60 * enclosure, 0.08f, 4.5f);
        est.wetSendGain       = std::clamp(enclosure * (0.15f + est.rt60Seconds * 0.12f), 0.02f, 0.65f);
        return est;
    }

private:
    SolverConfig cfg_;
};

} // namespace sao
