// SpatialAudioOcclusion.cs
// Unity / Godot C# acoustic occlusion & room reverb solver.
// Made by Rishon — free to use with credit.

using System;

namespace SpatialAudio
{
    public enum AcousticMaterial
    {
        Air = 0,
        Foliage,
        Glass,
        Drywall,
        Wood,
        Concrete,
        Metal
    }

    public struct Vec3
    {
        public float X, Y, Z;
        public Vec3(float x, float y, float z) { X = x; Y = y; Z = z; }

        public static Vec3 operator +(Vec3 a, Vec3 b) => new Vec3(a.X + b.X, a.Y + b.Y, a.Z + b.Z);
        public static Vec3 operator -(Vec3 a, Vec3 b) => new Vec3(a.X - b.X, a.Y - b.Y, a.Z - b.Z);
        public static Vec3 operator *(Vec3 a, float s) => new Vec3(a.X * s, a.Y * s, a.Z * s);

        public float LengthSq => X * X + Y * Y + Z * Z;
        public float Length => (float)Math.Sqrt(LengthSq);
        public Vec3 Normalized()
        {
            float len = Length;
            return len > 1e-6f ? this * (1.0f / len) : new Vec3(0, 0, 0);
        }
    }

    public struct RayHit
    {
        public float Distance;
        public AcousticMaterial Material;
    }

    public struct AcousticResult
    {
        public float RawOcclusion;
        public float Occlusion;
        public float Gain;
        public float LowPassCutoffHz;
    }

    public class SourceState
    {
        public float SmoothedOcclusion;
        public float SmoothedCutoffHz = 22000f;
        public bool Initialized;
    }

    public delegate bool RaycastDelegate(Vec3 start, Vec3 end, out RayHit hit);

    public sealed class OcclusionSolver
    {
        public float ListenerRadius { get; set; } = 0.35f;
        public float SmoothingSpeedHz { get; set; } = 10.0f;
        public float MaxCutoffHz { get; set; } = 22000.0f;
        public float MinOccludedGain { get; set; } = 0.08f;

        private static (float occPerHit, float minCutoffHz) GetProps(AcousticMaterial mat) => mat switch
        {
            AcousticMaterial.Air      => (0.00f, 22000f),
            AcousticMaterial.Foliage  => (0.18f, 9500f),
            AcousticMaterial.Glass    => (0.48f, 4200f),
            AcousticMaterial.Drywall  => (0.58f, 2600f),
            AcousticMaterial.Wood     => (0.62f, 2200f),
            AcousticMaterial.Concrete => (0.85f, 750f),
            AcousticMaterial.Metal    => (0.90f, 550f),
            _                         => (0.70f, 1500f),
        };

        public AcousticResult Evaluate(
            Vec3 listenerPos,
            Vec3 listenerRight,
            Vec3 sourcePos,
            RaycastDelegate raycast,
            SourceState state,
            float deltaTimeSec)
        {
            var result = new AcousticResult { Gain = 1f, LowPassCutoffHz = MaxCutoffHz };
            Vec3 toSource = sourcePos - listenerPos;
            float dist = toSource.Length;
            if (dist < 0.05f || raycast == null) return result;

            Vec3 dir = toSource * (1.0f / dist);
            Vec3 right = listenerRight.Normalized();
            Vec3 up = new Vec3(
                dir.Y * right.Z - dir.Z * right.Y,
                dir.Z * right.X - dir.X * right.Z,
                dir.X * right.Y - dir.Y * right.X
            ).Normalized();

            Vec3[] offsets =
            {
                new Vec3(0, 0, 0),
                right * ListenerRadius,
                right * -ListenerRadius,
                up * (ListenerRadius * 0.7f),
                up * (-ListenerRadius * 0.7f),
            };
            float[] weights = { 0.36f, 0.18f, 0.18f, 0.14f, 0.14f };

            float weightedOcc = 0f;
            float weightedCut = 0f;

            for (int i = 0; i < offsets.Length; i++)
            {
                Vec3 p0 = listenerPos + offsets[i];
                Vec3 p1 = sourcePos + offsets[i] * 0.5f;
                if (raycast(p0, p1, out RayHit hit))
                {
                    var (occLoss, minHz) = GetProps(hit.Material);
                    weightedOcc += weights[i] * occLoss;
                    weightedCut += weights[i] * minHz;
                }
                else
                {
                    weightedCut += weights[i] * MaxCutoffHz;
                }
            }

            result.RawOcclusion = Math.Clamp(weightedOcc, 0f, 1f);
            float targetCutoff = Math.Clamp(weightedCut, 350f, MaxCutoffHz);

            if (!state.Initialized || deltaTimeSec <= 0f)
            {
                state.SmoothedOcclusion = result.RawOcclusion;
                state.SmoothedCutoffHz = targetCutoff;
                state.Initialized = true;
            }
            else
            {
                float alpha = 1f - (float)Math.Exp(-SmoothingSpeedHz * deltaTimeSec);
                state.SmoothedOcclusion += (result.RawOcclusion - state.SmoothedOcclusion) * alpha;
                state.SmoothedCutoffHz += (targetCutoff - state.SmoothedCutoffHz) * alpha;
            }

            result.Occlusion = state.SmoothedOcclusion;
            result.LowPassCutoffHz = state.SmoothedCutoffHz;
            result.Gain = Math.Max(MinOccludedGain, 1f - result.Occlusion * 0.85f);
            return result;
        }
    }
}
