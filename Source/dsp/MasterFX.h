#pragma once
#include "Params.h"

namespace ta
{
class MasterFX
{
public:
    void prepare (double fs); void reset();
    void update (const float* v);
    void process (double* l, double* r, int n);
    double gainReductionDb() const { return grDb; }
private:
    double fs = 48000; bool anyActive = false; Ramp eqW, cpW, saW, swW, drive, saMix, make, wid, ms, rot, mono; OnePole mLp[2];
    Biquad eq[2][5]; float eqLast[9] {}; double det = 0, detHp = 0, detHpA = 0, grSm = 0, grDb = 0; int cpChar = 0; double thr = 0, ratio = 1, knee = 0, atk = 0, rl = 0, rlSlow = 0; int saType = 0; SwitchFader saFade;
    double upZ[2][2][4] {}, dnZ[2][2][4] {}; DCBlock dc[2];
    double sat (double x) const;
};
} // namespace ta
