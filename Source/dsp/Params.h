#pragma once
// Single source of truth for every parameter: DSP, host automation, presets, morph and GUI all read this table.
#include "Common.h"
#include <string>

namespace ta
{
enum Eng { EA = 0, ED, EX, kNumEngines };
constexpr int kNumRoutes = 16;      // raise to 32 to extend the matrix: table, DSP and GUI follow
constexpr int kNumSteps  = 16;
constexpr int kNumLfos   = 3;
constexpr int kMorphSlots = 5;

// Local offsets inside repeated groups ---------------------------------------------------------
namespace Ph { enum { On, Material, Resonance, Decay, Damping, Excite, Transient, Tension, Stiffness, Bright, Body, Disperse, Dynamics, Character, Mix, N }; }
namespace Dg { enum { On, Char, Amount, Bits, Rate, Sat, Noise, Wow, Flutter, Dropout, Crackle, Env, EnvTime, Mix, N }; }
namespace Rt { enum { Level, Pan, Width, Phase, Mute, Solo, Bypass, N }; }
namespace Ln { enum { On, Start, End, Intensity, Curve, Smooth, Shape, N }; }
namespace Fd { enum { On, Start, Release, N }; }
namespace Lf { enum { Rate, Shape, Sync, Div, N }; }
namespace St { enum { Value, On, Prob, Length, Smooth, N }; }
namespace Mx { enum { On, Source, Dest, Amount, Min, Max, Polarity, Smooth, N }; }
namespace Ly { enum { Level, Decay, Damp, Width, N }; }

enum Lane { LBloom, LBody, LDensity, LDegrade, LGranular, LSpectral, kNumLanes };
constexpr int lanesFor (int engine) { return engine == EX ? 6 : 4; }

namespace P
{
enum : int
{
    InGain, OutGain, Mix, WetTrim, Width_, // Width_ is the global wet width
    Mass, Density, Body, Depth, Bloom, Wide,
    RouteMode, SerialOrder, XLow, XHigh, XSlope, XPhase,
    SInA, SInD, SInX, SAD, SAX, SDA, SDX, SXA, SXD,
    AnOn, AnAlgo, AnDecay, AnPre, AnSize, AnDensity, AnDiff, AnDamp, AnModD, AnModR, AnChar, AnSat, AnEL, AnWidth,
    DgOn, DgChar, DgDecay, DgPre, DgSize, DgDensity, DgDiff, DgDamp, DgMod, DgEL, DgWidth, DgDepth,
    ExOn, ExDecay, ExPre, ExSize, ExDensity, ExDiff, ExDamp, ExMod, ExWidth, ExFdn,
    GrSize, GrDensity, GrScatter, GrPos, GrPitch, GrPitchRnd, GrRev, GrRevProb, GrDir, GrFb, GrSpread, GrMix, GrBuffer,
    SpSize, SpBlur, SpDecay, SpFb, SpShift, SpSpread, SpPitch, SpHarm, SpDensity, SpLo, SpHi, SpMix,
    TmReverse, TmStretch, TmWarp, TmScatter, TmVarDecay, TmDrift, TmBlur,
    FzReverb, FzGrain, FzSpectral, FzMode, FzCapture,
    BdOn, BdLowMid, BdDensity, BdWeight, BdBloom, BdSat, BdDecay,
    TaOn, TaTrigger, TaPlay, TaPos, TaRate, TaUnit, TaThresh, TaRearm, TaManual,
    RmOn, RmSync, RmRate, RmDepth, RmPhase, RmSwing, RmShape, RmSmooth, RmDiv, RmTarget, RmA, RmD, RmX,
    SqOn, SqMode, SqDiv, SqLen, SqSwing, SqHuman, SqRetrig, SqReset,
    EnvAtk, EnvRel, RndRate, Manual, MidiCC,
    EqOn, EqLsF, EqLsG, EqMidF, EqMidG, EqMidQ, EqHsF, EqHsG, EqLc, EqHc,
    CpOn, CpChar, CpThr, CpRatio, CpAtk, CpRel, CpKnee, CpMake,
    SaOn, SaType, SaDrive, SaMix,
    SwOn, SwWidth, SwRot, SwMS, SwMono,
    FxScope,
    MorphOn, MorphPos,
    PhysBase,
    DegBase   = PhysBase + 4 * Ph::N,            // physica: global, analog, digital, experimental
    RetBase   = DegBase + 3 * Dg::N,
    LayerBase = RetBase + 3 * Rt::N,             // early body, dense core, long tail
    LaneBase  = LayerBase + 3 * Ly::N,
    FadeBase  = LaneBase + (4 + 4 + 6) * Ln::N,
    LfoBase   = FadeBase + 3 * Fd::N,
    StepBase  = LfoBase + kNumLfos * Lf::N,
    MatBase   = StepBase + kNumSteps * St::N,
    Count     = MatBase + kNumRoutes * Mx::N
};
constexpr int phys  (int inst, int p)          { return PhysBase + inst * Ph::N + p; }
constexpr int deg   (int e, int p)             { return DegBase + e * Dg::N + p; }
constexpr int ret   (int e, int p)             { return RetBase + e * Rt::N + p; }
constexpr int layer (int l, int p)             { return LayerBase + l * Ly::N + p; }
constexpr int lane  (int e, int l, int p)      { return LaneBase + (e * 4 + l) * Ln::N + p; }
constexpr int fade  (int e, int p)             { return FadeBase + e * Fd::N + p; }
constexpr int lfo   (int i, int p)             { return LfoBase + i * Lf::N + p; }
constexpr int step  (int i, int p)             { return StepBase + i * St::N + p; }
constexpr int route (int i, int p)             { return MatBase + i * Mx::N + p; }
}

enum ModSource { MsLfo1, MsLfo2, MsLfo3, MsSeq, MsEnv, MsRandom, MsManual, MsMidi, MsRhythm, kNumSources };
enum ModDest { MdNone, MdDecay, MdSize, MdDamping, MdDiffusion, MdWidth, MdGrainSize, MdScatter, MdPitch, MdBlur, MdFeedback,
               MdDegrade, MdMix, MdDensity, MdFzTexture, MdFzPosition, MdMass, MdBody, MdBloom, MdDepth,
               MdGrainMix, MdSpecMix, MdSpecShift, MdTimePos, MdTimeRate, MdMorph, MdResonance, kNumDests };

enum class PType { Float, Bool, Choice };

struct ParamDef
{
    std::string id, name, unit;
    float min = 0, max = 1, def = 0, skew = 1;   // plain = min + (max - min) * norm^skew
    PType type = PType::Float;
    std::vector<std::string> choices;
    bool morphable = true;

    bool  discrete() const { return type != PType::Float; }
    float toPlain (float n) const
    {
        n = std::min (1.0f, std::max (0.0f, n));
        if (discrete()) return std::round (min + (max - min) * n);
        return min + (max - min) * (skew == 1.0f ? n : std::pow (n, skew));
    }
    float toNorm (float p) const
    {
        const float n = std::min (1.0f, std::max (0.0f, (p - min) / (max - min)));
        return skew == 1.0f ? n : std::pow (n, 1.0f / skew);
    }
};

const std::vector<ParamDef>& paramTable();
int findParam (const std::string& id);           // -1 when unknown
} // namespace ta
