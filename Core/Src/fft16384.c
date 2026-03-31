#include "arm_math.h"
#include "arm_const_structs.h"
#include "fft_tables.h"
#include <stdint.h>

static float workY[2*4096];
// in_x[16384] 你的实数输入

// complex multiply: (ar+jai)*(br+jbi)
static inline void cmul_f32(float ar, float ai, float br, float bi, float *cr, float *ci)
{
    *cr = ar * br - ai * bi;
    *ci = ar * bi + ai * br;
}



// (a+jb)*(-j) = b + j(-a)
static inline void mul_neg_j(float ar, float ai, float *cr, float *ci)
{
    *cr = ai;
    *ci = -ar;
}

/*
 * rfft N=8192 half spectrum (k=0..4096) using one CFFT4096.
 *
 * in_x:        8192 real
 * out_X:       4097 complex bins interleaved
 * tw16384_plus length 2*16384, format (cos, +sin)
 */
void rfft8192(
    const float *in_x,
    float *out_X
)
{
    // pack y[n] = x[2n] + j x[2n+1]
    for (uint32_t n = 0; n < 4096; n++) {
        workY[2U*n + 0U] = in_x[2U*n + 0U];
        workY[2U*n + 1U] = in_x[2U*n + 1U];
    }

    arm_cfft_f32(&arm_cfft_sR_f32_len4096, workY, 0, 1);

    // DC / Nyquist from Y0
    float y0r = workY[0], y0i = workY[1];
    out_X[0]            = y0r + y0i;  out_X[1]            = 0.0f; // X[0]
    out_X[2U*4096U]     = y0r - y0i;  out_X[2U*4096U + 1] = 0.0f; // X[4096]

    // k=1..4095
    for (uint32_t k = 1; k < 4096; k++)
    {
        // A = Y[k]
        float Ar = workY[2U*k + 0U];
        float Ai = workY[2U*k + 1U];

        // B = conj(Y[4096-k])
        uint32_t km = 4096U - k;
        float Br = workY[2U*km + 0U];
        float Bi = -workY[2U*km + 1U];

        // E = 0.5*(A + B)
        float Er = 0.5f * (Ar + Br);
        float Ei = 0.5f * (Ai + Bi);

        // O = 0.5*(A - B)
        float Or = 0.5f * (Ar - Br);
        float Oi = 0.5f * (Ai - Bi);

        // W8192^k from W16384^(2k): index = 2*(2k) = 4k
        float wr = tw8192[2U*k + 0U];
        float wi = tw8192[2U*k + 1U];   // +sin表 => 取反当 -sin 用

        // T = (-j) * W * O
        float Pr, Pi;
        cmul_f32(Or, Oi, wr, wi, &Pr, &Pi);    // P = W*O
        float Tr, Ti;
        mul_neg_j(Pr, Pi, &Tr, &Ti);           // T = (-j)*P

        out_X[2U*k + 0U] = Er + Tr;
        out_X[2U*k + 1U] = Ei + Ti;
    }
}