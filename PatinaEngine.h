#pragma once
// PATINA (NINE HANDS | DSP) - moteur audio.
// Chaine (stereo), dans l'ordre :
//   INPUT -> [NOISE si PRE] -> WOBBLE -> DISTORT -> DIGITAL -> SPACE -> MAGNETIC -> EQ (CUT puis TONE)
//   -> [NOISE si POST] -> WIDTH -> OUTPUT -> garde-fou (limiteur doux au-dessus de -0,2 dBFS).
// Chaque module : gros potard = quantite (0 = module transparent), FLUX = fluctuations aleatoires propres au module.
// MAGNITUDE dose les six gros potards et INPUT / OUTPUT / EQ en meme temps.
// Anti-craquements : tous les reglages continus sont lisses (une constante de temps par echantillon),
// interrupteurs de modules et changements de type en fondu, aucun saut de retard (ligne a retard interpolee),
// latence constante (WOBBLE + suréchantillonnage de DISTORT) annoncee a l'hote, chemin sec toujours aligne.
// Aucun appel a JUCE : ce fichier se compile seul (dsp_test.cpp).
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include <array>
#include <atomic>
#include <algorithm>

namespace patina
{
constexpr double pi = 3.14159265358979323846;
constexpr double twoPi = 2.0 * pi;

//============================================================================== listes
constexpr int numNoiseTypes = 16;
inline const char* noiseTypeName (int i)
{
    static const char* n[numNoiseTypes] = { "VINYL 1", "VINYL 2", "TAPE 7.5", "TAPE 15", "CASSETTE", "VHS MACHINE", "RADIO",
                                            "HUM 50 HZ", "HUM 60 HZ", "STUDIO", "STOMPBOX", "8-BIT", "WHITE", "PINK",
                                            "ELECTRIC", "LUNAR LINK" };
    return n[std::clamp (i, 0, numNoiseTypes - 1)];
}
constexpr int numDistTypes = 6;
inline const char* distTypeName (int i)
{
    static const char* n[numDistTypes] = { "TUBE", "TUBEPAIR", "TRANSFORMER", "SPEAKER", "SHAPER", "FOLDBACK" };
    return n[std::clamp (i, 0, numDistTypes - 1)];
}

//============================================================================== outils
struct Rng
{
    uint64_t s = 0x9E3779B97F4A7C15ull;
    explicit Rng (uint64_t seed = 1) { s ^= seed * 0xD1B54A32D192ED03ull; if (! s) s = 1; }
    inline double uni()      // [-1, 1)
    {
        s ^= s << 13; s ^= s >> 7; s ^= s << 17;
        return (double) (s >> 11) * (2.0 / 9007199254740992.0) - 1.0;
    }
    inline double unit() { return 0.5 * (uni() + 1.0); }
    inline double gauss() { return (uni() + uni() + uni() + uni()) * 0.8660254; }
};

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    inline double process (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
    void set (double nb0, double nb1, double nb2, double a0, double na1, double na2)
    { b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0; }
    void identity() { set (1, 0, 0, 1, 0, 0); }
    static double clampF (double fs, double f) { return std::clamp (f, 5.0, fs * 0.46); }
    void lowpass (double fs, double f, double q)
    {
        const double w = twoPi * clampF (fs, f) / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass (double fs, double f, double q)
    {
        const double w = twoPi * clampF (fs, f) / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void bandpass (double fs, double f, double q)
    {
        const double w = twoPi * clampF (fs, f) / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set (al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
    void peak (double fs, double f, double q, double db)
    {
        const double A = std::pow (10.0, db / 40.0), w = twoPi * clampF (fs, f) / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void lowShelf (double fs, double f, double db)
    {
        const double A = std::pow (10.0, db / 40.0), w = twoPi * clampF (fs, f) / fs, c = std::cos (w), sn = std::sin (w);
        const double al = sn / 2 * std::sqrt (2.0), sq = 2 * std::sqrt (A) * al;
        set (A * ((A + 1) - (A - 1) * c + sq), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sq),
             (A + 1) + (A - 1) * c + sq, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sq);
    }
    void highShelf (double fs, double f, double db)
    {
        const double A = std::pow (10.0, db / 40.0), w = twoPi * clampF (fs, f) / fs, c = std::cos (w), sn = std::sin (w);
        const double al = sn / 2 * std::sqrt (2.0), sq = 2 * std::sqrt (A) * al;
        set (A * ((A + 1) + (A - 1) * c + sq), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sq),
             (A + 1) - (A - 1) * c + sq, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sq);
    }
};

// filtre a variables d'etat : coefficient modifiable a chaque echantillon sans craquement
struct Svf
{
    double ic1 = 0, ic2 = 0, g = 0, k = 1.414, a1 = 0, a2 = 0, a3 = 0;
    void set (double fs, double f, double q)
    {
        g = std::tan (pi * std::clamp (f, 5.0, fs * 0.46) / fs); k = 1.0 / q;
        a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    // renvoie lp, bp, hp
    inline void tick (double v0, double& lp, double& bp, double& hp)
    {
        const double v3 = v0 - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
        lp = v2; bp = v1; hp = v0 - k * v1 - v2;
    }
    inline double lp (double x) { double l, b, h; tick (x, l, b, h); return l; }
    inline double hp (double x) { double l, b, h; tick (x, l, b, h); return h; }
    void reset() { ic1 = ic2 = 0; }
};

struct OnePole        // lissage / passe-bas d'ordre 1
{
    double a = 1, y = 0;
    void setTime (double fs, double seconds) { a = seconds <= 0 ? 1.0 : 1.0 - std::exp (-1.0 / (seconds * fs)); }
    void setFreq (double fs, double f) { a = 1.0 - std::exp (-twoPi * std::min (f, fs * 0.45) / fs); }
    inline double process (double x) { y += a * (x - y); return y; }
    void snap (double v) { y = v; }
};

struct DcBlock
{
    double x1 = 0, y1 = 0, r = 0.9995;
    void prepare (double fs, double hz = 8.0) { r = std::exp (-twoPi * hz / fs); }
    inline double process (double x) { const double y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
    void reset() { x1 = y1 = 0; }
};

// bruit aleatoire lisse (fluctuation lente), valeur ~[-1, 1]
struct Drift
{
    double a = 0, y1 = 0, y2 = 0, norm = 1;
    void set (double fs, double fc)
    {
        a = 1.0 - std::exp (-twoPi * std::max (0.01, fc) / fs);
        norm = std::sqrt (1.0 / std::max (1e-12, a)) * 0.55;
    }
    inline double next (Rng& r)
    {
        y1 += a * (r.uni() - y1);
        y2 += a * (y1 - y2);
        return std::clamp (y2 * norm, -1.6, 1.6);
    }
};

// rampe lineaire vers une cible en N echantillons (parametres ponctuels)
struct Ramp
{
    double v = 0, target = 0, step = 0; int left = 0;
    void snap (double x) { v = target = x; left = 0; step = 0; }
    void go (double x, int n) { if (x == target) return; target = x; left = std::max (1, n); step = (target - v) / left; }
    inline double next() { if (left > 0) { v += step; if (--left == 0) v = target; } return v; }
};

// ligne a retard avec lecture interpolee (Hermite 4 points)
struct DelayLine
{
    std::vector<float> buf; int mask = 0, w = 0;
    void prepare (int maxSamples)
    {
        int n = 1; while (n < maxSamples + 8) n <<= 1;
        buf.assign ((size_t) n, 0.0f); mask = n - 1; w = 0;
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    inline void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }
    inline float tap (int d) const { return buf[(size_t) ((w - 1 - d) & mask)]; }
    inline float read (double d) const      // d en echantillons (>= 1)
    {
        const int i = (int) d; const double f = d - i;
        const float xm1 = tap (i - 1), x0 = tap (i), x1 = tap (i + 1), x2 = tap (i + 2);
        const double c0 = x0, c1 = 0.5 * (x1 - xm1), c2 = xm1 - 2.5 * x0 + 2.0 * x1 - 0.5 * x2, c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
        return (float) (((c3 * f + c2) * f + c1) * f + c0);
    }
};

// demi-bande FIR (fenetre de Kaiser) pour le suréchantillonnage 2x (montee et descente)
struct HalfBand
{
    static constexpr int N = 47;                 // 4k+3 : un coefficient sur deux nul
    double h[N] {};
    int pos = 0;
    void design()
    {
        const double beta = 7.0;
        auto bessel0 = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
        const int M = N - 1;
        double sum = 0;
        for (int n = 0; n < N; ++n)
        {
            const double m = n - M / 2.0;
            const double sinc = m == 0 ? 0.5 : std::sin (pi * m * 0.5) / (pi * m);
            const double r = 2.0 * n / M - 1.0;
            const double win = bessel0 (beta * std::sqrt (std::max (0.0, 1 - r * r))) / bessel0 (beta);
            h[n] = sinc * win; sum += h[n];
        }
        for (auto& v : h) v /= sum;              // gain DC = 1
        for (int n = 0; n < N; ++n) if (n != M / 2 && ((n - M / 2) % 2 == 0)) h[n] = 0;
        index();
    }
    int nz[N] {}; int numNz = 0;
    double xs2[2 * N] {};
    void reset() { std::fill (std::begin (xs2), std::end (xs2), 0.0); pos = 0; }
    void index() { numNz = 0; for (int n = 0; n < N; ++n) if (std::abs (h[n]) > 1e-15) nz[numNz++] = n; }
    inline double process (double x)
    {
        // tampon double : lecture contigue sans modulo
        pos = pos == 0 ? N - 1 : pos - 1;
        xs2[pos] = xs2[pos + N] = x;
        const double* p = xs2 + pos;
        double y = 0;
        for (int i = 0; i < numNz; ++i) y += h[nz[i]] * p[nz[i]];
        return y;
    }
};

// suréchantillonnage 4x (deux etages 2x), latence fixe : (N-1)/2 a 2x + (N-1)/2 a 4x, montee + descente
struct Oversampler4
{
    HalfBand up1, up2a, dn2, dn1;
    void prepare() { up1.design(); up2a.design(); dn2.design(); dn1.design(); reset(); }
    void reset() { up1.reset(); up2a.reset(); dn2.reset(); dn1.reset(); }
    static double latency() { return (HalfBand::N - 1) / 2.0 * 2.0 / 2.0 + (HalfBand::N - 1) / 2.0 * 2.0 / 4.0; }
    inline void up (double x, double o[4])
    {
        const double a = up1.process (2 * x), b = up1.process (0);
        o[0] = up2a.process (2 * a); o[1] = up2a.process (0);
        o[2] = up2a.process (2 * b); o[3] = up2a.process (0);
    }
    inline double down (const double o[4])
    {
        const double a = dn2.process (o[0]); dn2.process (o[1]);
        const double b = dn2.process (o[2]); dn2.process (o[3]);
        const double y = dn1.process (a); dn1.process (b);
        return y;
    }
};

// suiveur d'enveloppe (valeur absolue, attaque / relachement)
struct Env
{
    double att = 0.01, rel = 0.001, y = 0;
    void set (double fs, double aMs, double rMs) { att = 1 - std::exp (-1.0 / (aMs * 0.001 * fs)); rel = 1 - std::exp (-1.0 / (rMs * 0.001 * fs)); }
    inline double process (double x) { x = std::abs (x); y += (x > y ? att : rel) * (x - y); return y; }
};

inline double dbToGain (double db) { return std::pow (10.0, db / 20.0); }
inline double lerp (double a, double b, double t) { return a + (b - a) * t; }

//============================================================================== reglages
struct Settings
{
    double magnitude = 1.0;
    double inputDb = 0, outputDb = 0, width = 1.0;
    bool eqOn = true; double lowCut = 20, highCut = 20000; bool lowHard = false, highHard = false;
    double tone = 0; bool toneMid = false;
    bool bypass = false;           // contournement de l'hote : sortie = entree retardee de la latence (fondu 20 ms)

    bool on[6] { true, true, true, true, true, true };
    double amount[6] {};           // gros potards
    double flux[6] {};

    int noiseType = 0; double noiseTone = 0, noiseFollow = 0, noiseDuck = 0; bool noisePost = false;
    double wobBalance = 0.5, wowRate = 1.0, flutterRate = 10.0, wobMix = 1.0; bool wobStereo = false;
    int distType = 0; double distLo = 20, distHi = 20000, distMix = 1.0;
    double digBalance = 0.5, digLo = 20, digHi = 20000, digSmooth = 0, digMix = 1.0; bool digCut = false;
    double spaceDecay = 0.5, spaceLo = 20, spaceHi = 20000, spacePredelay = 0; bool spaceStereo = true;
    double magBalance = 0.5, magRate = 0.5, magDropouts = 0; bool magStereo = false;
};

//============================================================================== modules
// ---------------------------------------------------------------- NOISE
class NoiseGen
{
public:
    void prepare (double sr, uint64_t seed)
    {
        fs = sr; rng = Rng (seed); rngR = Rng (seed * 7 + 3);
        for (int c = 0; c < 2; ++c)
        {
            hp[c].highpass (fs, 180, 0.6); lp[c].lowpass (fs, 9000, 0.6); bp[c].bandpass (fs, 1800, 0.7);
            crk[c].bandpass (fs, 2600, 0.9); rumble[c].lowpass (fs, 45, 0.7); radio[c].bandpass (fs, 1400, 0.9);
            vhs[c].lowpass (fs, 5200, 0.8); hissShelf[c].highShelf (fs, 4000, 4.0);
            pinkB[c].fill (0.0); brown[c] = 0;
        }
        flicker.set (fs, 0.35); fade.set (fs, 0.8);
        humPhase = 0; whinePhase = 0; bitHold[0] = bitHold[1] = 0; bitPh = 0;
        sputter = 0; beepT = 1.0; beepEnv = 0; beepOn = false;
    }

    // une paire d'echantillons de bruit (avant niveau), RMS ~ 0,1 (-20 dBFS) pour chaque type
    void next (int type, double& l, double& r)
    {
        double w[2], p[2];
        for (int c = 0; c < 2; ++c)
        {
            Rng& rr = c == 0 ? rng : rngR;
            w[c] = rr.gauss();
            auto& b = pinkB[c];      // bruit rose (Paul Kellet)
            b[0] = 0.99886 * b[0] + w[c] * 0.0555179; b[1] = 0.99332 * b[1] + w[c] * 0.0750759;
            b[2] = 0.96900 * b[2] + w[c] * 0.1538520; b[3] = 0.86650 * b[3] + w[c] * 0.3104856;
            b[4] = 0.55000 * b[4] + w[c] * 0.5329522; b[5] = -0.7616 * b[5] - w[c] * 0.0168980;
            p[c] = (b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w[c] * 0.5362) * 0.11; b[6] = w[c] * 0.115926;
            brown[c] = brown[c] * 0.996 + w[c] * 0.02;
        }
        const double fl = flicker.next (rng);
        switch (type)
        {
            case 0: case 1:          // VINYL : craquements, crepitement, ronflement de platine
            {
                const double dens = type == 0 ? 0.0009 : 0.0028;
                for (int c = 0; c < 2; ++c)
                {
                    Rng& rr = c == 0 ? rng : rngR;
                    double imp = 0;
                    if (rr.unit() < dens) imp = rr.uni() * (0.4 + 0.6 * rr.unit()) * 9.0;
                    if (rr.unit() < 0.00004 * (type + 1)) imp += (rr.uni() > 0 ? 1 : -1) * 26.0;          // gros clic
                    const double cr = crk[c].process (imp);
                    const double surface = hp[c].process (p[c]) * 0.22;
                    const double rum = rumble[c].process (brown[c] * 6.0) * 0.9;
                    (c == 0 ? l : r) = cr * 0.22 + surface * 0.35 + rum * 0.35;
                }
                break;
            }
            case 2: case 3: case 4:  // bande : souffle (plus brillant pour 7,5 et la cassette)
            {
                const double tilt = type == 2 ? 1.25 : type == 3 ? 0.8 : 1.5;
                for (int c = 0; c < 2; ++c)
                {
                    double v = hp[c].process (lerp (p[c] * 2.2, w[c] * 0.6, type == 4 ? 0.55 : 0.35));
                    v = hissShelf[c].process (v) * tilt;
                    v *= 1.0 + 0.12 * fl;
                    (c == 0 ? l : r) = v * (type == 3 ? 0.65 : 0.9);
                }
                break;
            }
            case 5:                  // VHS : souffle bande etroite + sifflement de balayage + bourdonnement
            {
                whinePhase += 15734.0 / fs; if (whinePhase > 1) whinePhase -= 1;
                humPhase += 60.0 / fs; if (humPhase > 1) humPhase -= 1;
                const double whine = std::sin (twoPi * whinePhase) * 0.012;
                const double hum = (std::sin (twoPi * humPhase) + 0.4 * std::sin (2 * twoPi * humPhase)) * 0.025;
                for (int c = 0; c < 2; ++c)
                {
                    double v = vhs[c].process (hp[c].process (w[c] * 0.55 + p[c])) * 1.1;
                    if ((c == 0 ? rng : rngR).unit() < 0.0004) v += (c == 0 ? rng : rngR).uni() * 0.8;
                    (c == 0 ? l : r) = v * (1.0 + 0.2 * fl) + whine + hum;
                }
                break;
            }
            case 6:                  // RADIO : bande de la voix, evanouissements, parasites
            {
                const double f = 0.65 + 0.35 * fade.next (rngR);
                for (int c = 0; c < 2; ++c)
                {
                    double v = radio[c].process (w[c]) * 0.55 * f;
                    if ((c == 0 ? rng : rngR).unit() < 0.0012) v += (c == 0 ? rng : rngR).uni() * 0.6;
                    (c == 0 ? l : r) = v;
                }
                break;
            }
            case 7: case 8:          // HUM : secteur et harmoniques impaires + buzz de redressement
            {
                humPhase += (type == 7 ? 50.0 : 60.0) / fs; if (humPhase > 1) humPhase -= 1;
                const double t = twoPi * humPhase;
                const double h = 0.10 * std::sin (t) + 0.05 * std::sin (3 * t) + 0.03 * std::sin (5 * t) + 0.012 * std::sin (7 * t)
                               + 0.02 * (std::abs (std::sin (t)) - 0.6366);
                l = h * (1.0 + 0.05 * fl) + w[0] * 0.004; r = h * (1.0 + 0.05 * fl) + w[1] * 0.004;
                break;
            }
            case 9:                  // STUDIO : ambiance de piece (grave, doux)
                for (int c = 0; c < 2; ++c)
                    (c == 0 ? l : r) = lp[c].process (brown[c] * 3.0 + p[c] * 0.7) * 0.9;
                break;
            case 10:                 // STOMPBOX : souffle de fuzz + petit ronflement
            {
                humPhase += 60.0 / fs; if (humPhase > 1) humPhase -= 1;
                const double hum = std::sin (twoPi * humPhase) * 0.02;
                for (int c = 0; c < 2; ++c)
                {
                    const double v = bp[c].process (w[c]) * 0.75;
                    (c == 0 ? l : r) = std::tanh (v * 2.0) * 0.32 + hum;
                }
                break;
            }
            case 11:                 // 8-BIT : bruit echantillonne-bloque et quantifie
            {
                bitPh += 11025.0 / fs;
                if (bitPh >= 1) { bitPh -= 1; bitHold[0] = std::round (rng.uni() * 4) / 4; bitHold[1] = std::round (rngR.uni() * 4) / 4; }
                l = bitHold[0] * 0.17; r = bitHold[1] * 0.17;
                break;
            }
            case 12: l = w[0] * 0.1; r = w[1] * 0.1; break;           // WHITE
            case 14:                 // ELECTRIC : buzz de redressement (100 Hz) riche en harmoniques, gresillements, coupures breves
            {
                humPhase += 50.0 / fs; if (humPhase > 1) humPhase -= 1;
                const double t = twoPi * humPhase;
                const double rect = std::abs (std::sin (t));                                  // double alternance
                const double buzz = std::pow (rect, 6.0) - 0.246;                            // pointes serrees : buzz aigu
                if (rng.unit() < 0.00025) sputter = 0.02 + 0.08 * rng.unit();              // gresillement (faux contact)
                sputter = std::max (0.0, sputter - 1.0 / fs);
                const double arc = sputter > 0 ? (rng.unit() < 0.35 ? rng.uni() : 0.0) * 0.9 : 0.0;
                for (int c = 0; c < 2; ++c)
                {
                    const double hiss = bp[c].process (w[c]) * 0.05;
                    (c == 0 ? l : r) = buzz * 0.32 * (1.0 + 0.08 * fl) + crk[c].process (arc) * 0.5 + hiss;
                }
                break;
            }
            case 15:                 // LUNAR LINK : liaison radio lointaine, souffle filtre qui respire, bips d'alternat
            {
                const double f = 0.55 + 0.45 * fade.next (rngR);
                beepT -= 1.0 / fs;
                if (beepT <= 0) { beepOn = ! beepOn; beepT = beepOn ? 0.25 : 2.5 + 5.0 * rng.unit(); }
                whinePhase += 2525.0 / fs; if (whinePhase > 1) whinePhase -= 1;
                beepEnv += ((beepOn ? 1.0 : 0.0) - beepEnv) * (1.0 - std::exp (-1.0 / (0.004 * fs)));
                const double beep = std::sin (twoPi * whinePhase) * 0.09 * beepEnv;
                for (int c = 0; c < 2; ++c)
                {
                    double v = radio[c].process (w[c] * 0.8 + p[c] * 0.6) * 0.5 * f;
                    if ((c == 0 ? rng : rngR).unit() < 0.0006) v += (c == 0 ? rng : rngR).uni() * 0.5;
                    (c == 0 ? l : r) = std::tanh (v * 1.6) * 0.7 + beep;
                }
                break;
            }
            default: l = p[0] * 0.55; r = p[1] * 0.55; break;          // PINK
        }
    }

private:
    double fs = 48000;
    Rng rng { 1 }, rngR { 2 };
    Biquad hp[2], lp[2], bp[2], crk[2], rumble[2], radio[2], vhs[2], hissShelf[2];
    std::array<double, 7> pinkB[2] {};
    double brown[2] {};
    Drift flicker, fade;
    double humPhase = 0, whinePhase = 0, bitHold[2] {}, bitPh = 0;
    double sputter = 0, beepT = 1.0, beepEnv = 0; bool beepOn = false;
};

//============================================================================== moteur
class Engine
{
public:
    static constexpr double wobCentreMs = 14.0;            // retard central du WOBBLE (= latence fixe)
    static constexpr double wobSwingMs = 12.0;             // excursion maxi

    void prepare (double sampleRate, int /*maxBlock*/)
    {
        fs = sampleRate;
        const int wobMax = (int) std::ceil ((wobCentreMs + wobSwingMs + 2.0) * 0.001 * fs);
        for (int c = 0; c < 2; ++c)
        {
            wobLine[c].prepare (wobMax);
            preLine[c].prepare ((int) std::ceil (0.30 * fs));
            byLine[c].prepare ((int) std::ceil (wobCentreMs * 0.001 * fs + Oversampler4::latency()) + 8);
            dcDist[c].prepare (fs, 8.0); dcOut[c].prepare (fs, 4.0);
            os[c].prepare(); restOs[c].prepare();
        }
        noise.prepare (fs, 11);
        calibrateNoise();
        // FDN de SPACE
        static const double baseMs[8] = { 31.7, 37.9, 41.3, 47.1, 53.3, 59.9, 67.1, 73.7 };
        for (int i = 0; i < 8; ++i)
        {
            fdn[i].prepare ((int) std::ceil ((baseMs[i] * 1.6 + 4) * 0.001 * fs));
            fdnLen[i] = baseMs[i] * 0.001 * fs * 1.25;
        }
        static const double apMs[4] = { 4.77, 3.59, 12.73, 9.31 };
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 4; ++i)
            {
                diff[c][i].prepare ((int) std::ceil (apMs[i] * 1.3 * 0.001 * fs) + 4);
                diffLen[c][i] = apMs[i] * (c == 0 ? 1.0 : 1.11) * 0.001 * fs;
            }
        for (int m = 0; m < 6; ++m)
        {
            fluxSlow[m].set (fs, 0.12 + 0.05 * m); fluxFast[m].set (fs, 1.6 + 0.4 * m);
        }
        wowNoise.set (fs, 0.6); wowNoiseR.set (fs, 0.55); flutNoise.set (fs, 8); flutNoiseR.set (fs, 7.5);
        wearNoise[0].set (fs, 1.2); wearNoise[1].set (fs, 1.05);
        envFollow.set (fs, 8, 180); envDuck.set (fs, 35, 350);
        msA = 1.0 - std::exp (-1.0 / (0.3 * fs));
        for (int c = 0; c < 2; ++c) { dropLp[c].set (fs, 18000, 0.7); dropEnv[c] = 1; dropState[c] = 0; dropTimer[c] = 0; }
        reset();
        prepared = true;
        first = true;
    }

    void reset()
    {
        for (int c = 0; c < 2; ++c)
        {
            wobLine[c].reset(); preLine[c].reset(); byLine[c].reset(); os[c].reset(); restOs[c].reset();
            dcDist[c].reset(); dcOut[c].reset();
            for (auto* f : { &distBand[c], &distBandHi[c], &digBand[c], &digBandHi[c], &eqLo1[c], &eqLo2[c], &eqHi1[c], &eqHi2[c],
                             &digSmooth1[c], &digSmooth2[c], &spLo[c], &spHi[c] })
                f->reset();
            transfLp[c].snap (0);
            toneLo[c].reset(); toneHi[c].reset(); toneMidF[c].reset(); noiseTiltLo[c].reset(); noiseTiltHi[c].reset();
            holdV[c] = 0;
            for (int i = 0; i < 4; ++i) diff[c][i].reset();
            dropLp[c].reset(); dropEnv[c] = 1; dropState[c] = 0; dropTimer[c] = 0;
        }
        for (int i = 0; i < 8; ++i) { fdn[i].reset(); fdnDamp[i] = 0; }
        spaceTail = 0; visAcc = 0; visN = 0; visWob = 0; visMag[0] = visMag[1] = 1;
        holdPh = 0; wowPh = 0; flutPh = 0; magPh = 0;
        envFollow.y = envDuck.y = 0;
        msIn[0] = msIn[1] = msOut[0] = msOut[1] = pkIn[0] = pkIn[1] = 0;
        peakOut[0] = peakOut[1] = 0;
    }

    int latencySamples() const { return (int) std::lround (wobCentreMs * 0.001 * fs + Oversampler4::latency()); }

    //------------------------------------------------------------------ traitement
    void process (float* const* io, int numCh, int n, const Settings& s)
    {
        if (! prepared) return;
        const double M = std::clamp (s.magnitude, 0.0, 1.0);
        if (first) { snapAll (s, M); first = false; }
        const double tSm = 0.025;                       // lissage des reglages continus
        const double aS = 1.0 - std::exp (-1.0 / (tSm * fs));
        const double aSlow = 1.0 - std::exp (-1.0 / (0.12 * fs));
        const double aEn = 1.0 / (0.015 * fs);         // fondu des interrupteurs : 15 ms
        const double aBy = 1.0 / (0.020 * fs);         // fondu du contournement : 20 ms

        // cibles (MAGNITUDE applique)
        double tAmt[6];
        for (int m = 0; m < 6; ++m) tAmt[m] = std::clamp (s.amount[m], 0.0, 1.0) * M;
        const double tInG = dbToGain (s.inputDb * M), tOutG = dbToGain (s.outputDb * M);
        const double tWidth = 1.0 + (std::clamp (s.width, 0.0, 2.0) - 1.0) * M;
        const double tLowCut = std::exp (lerp (std::log (20.0), std::log (std::clamp (s.lowCut, 20.0, 20000.0)), M));
        const double tHighCut = std::exp (lerp (std::log (20000.0), std::log (std::clamp (s.highCut, 20.0, 20000.0)), M));
        const double tTone = std::clamp (s.tone, -1.0, 1.0) * M;

        // changements de type : fondu (sortie du module a zero puis retour)
        if (s.noiseType != noiseTypeCur && noiseTypeFade <= 0) noiseTypeFade = 1;
        if (s.distType != distTypeCur && distXfade >= 1.0) { distTypeNext = s.distType; distXfade = 0.0; }

        for (int i = 0; i < n; ++i)
        {
            // ---------- lissage
            for (int m = 0; m < 6; ++m)
            {
                amt[m] += aS * (tAmt[m] - amt[m]);
                fluxAmt[m] += aS * (std::clamp (s.flux[m], 0.0, 1.0) - fluxAmt[m]);
                const double en = s.on[m] ? 1.0 : 0.0;
                enable[m] += std::clamp (en - enable[m], -aEn, aEn);
                fx[m] = fluxAmt[m] > 1e-4 ? (0.7 * fluxSlow[m].next (fluxRng) + 0.3 * fluxFast[m].next (fluxRng)) : 0.0;
            }
            inG += aS * (tInG - inG);
            outG += aS * (tOutG - outG);
            width += aS * (tWidth - width);
            lowCut += aSlow * (tLowCut - lowCut);  highCut += aSlow * (tHighCut - highCut);
            tone += aS * (tTone - tone);
            eqMix += std::clamp ((s.eqOn ? 1.0 : 0.0) - eqMix, -aEn, aEn);
            noiseTone += aS * (s.noiseTone - noiseTone); noiseFollow += aS * (s.noiseFollow - noiseFollow); noiseDuck += aS * (s.noiseDuck - noiseDuck);
            postMix += std::clamp ((s.noisePost ? 1.0 : 0.0) - postMix, -aEn * 0.5, aEn * 0.5);
            wobBal += aS * (s.wobBalance - wobBal); wowRate += aS * (s.wowRate - wowRate); flutRate += aS * (s.flutterRate - flutRate);
            wobMix += aS * (s.wobMix - wobMix);
            wobSt += std::clamp ((s.wobStereo ? 1.0 : 0.0) - wobSt, -aEn * 0.3, aEn * 0.3);
            distLo += aSlow * (s.distLo - distLo); distHi += aSlow * (s.distHi - distHi); distMix += aS * (s.distMix - distMix);
            digBal += aS * (s.digBalance - digBal); digLo += aSlow * (s.digLo - digLo); digHi += aSlow * (s.digHi - digHi);
            digSm += aS * (s.digSmooth - digSm); digMix += aS * (s.digMix - digMix);
            digCut += std::clamp ((s.digCut ? 1.0 : 0.0) - digCut, -aEn, aEn);
            spDecay += aS * (s.spaceDecay - spDecay); spLoF += aSlow * (s.spaceLo - spLoF); spHiF += aSlow * (s.spaceHi - spHiF);
            spPre += aSlow * (s.spacePredelay - spPre);
            spSt += std::clamp ((s.spaceStereo ? 1.0 : 0.0) - spSt, -aEn * 0.3, aEn * 0.3);
            magBal += aS * (s.magBalance - magBal); magRate += aS * (s.magRate - magRate); magDrop += aS * (s.magDropouts - magDrop);
            magSt += std::clamp ((s.magStereo ? 1.0 : 0.0) - magSt, -aEn * 0.3, aEn * 0.3);

            // coefficients recalcules toutes les 16 echantillons (filtres stables a la modulation)
            if ((coefTick++ & 15) == 0) updateCoefs();

            double x[2];
            x[0] = io[0][i];
            x[1] = numCh > 1 ? io[1][i] : io[0][i];
            if (! std::isfinite (x[0])) x[0] = 0;
            if (! std::isfinite (x[1])) x[1] = 0;
            byLine[0].push ((float) x[0]); byLine[1].push ((float) x[1]);
            x[0] *= inG; x[1] *= inG;

            // ---------- NOISE (genere ici, ajoute PRE maintenant ou POST apres l'EQ)
            double nz[2] { 0, 0 };
            {
                const double level = amt[0] * enable[0];
                const double envIn = envFollow.process (0.5 * (x[0] + x[1]));
                const double envD = envDuck.process (0.5 * (x[0] + x[1]));
                if (level > 1e-6 || noiseTypeFade > 0)
                {
                    double l, r;
                    noise.next (noiseTypeCur, l, r);
                    // TONE (inclinaison) et niveau
                    double g = noiseNorm[noiseTypeCur] * noiseLevel (noiseTypeCur) * std::pow (level, 1.6);
                    const double fdb = 20.0 * std::log10 (std::max (1e-6, envIn));
                    const double follow = std::clamp ((fdb + 54.0) / 36.0, 0.0, 1.0);
                    g *= lerp (1.0, follow, noiseFollow);
                    const double duck = std::clamp ((20.0 * std::log10 (std::max (1e-6, envD)) + 36.0) / 30.0, 0.0, 1.0);
                    g *= 1.0 - 0.92 * noiseDuck * duck;
                    g *= 1.0 + 0.45 * fluxAmt[0] * fx[0];
                    if (noiseTypeFade > 0)
                    {
                        noiseTypeFade -= 1.0 / (0.02 * fs);
                        if (noiseTypeFade <= 0.5 && noiseTypeCur != s.noiseType) noiseTypeCur = s.noiseType;
                        g *= std::abs (noiseTypeFade - 0.5) * 2.0;
                        if (noiseTypeFade < 0) noiseTypeFade = 0;
                    }
                    nz[0] = noiseTiltHi[0].process (noiseTiltLo[0].process (l)) * g;
                    nz[1] = noiseTiltHi[1].process (noiseTiltLo[1].process (r)) * g;
                }
                else if (noiseTypeCur != s.noiseType) noiseTypeCur = s.noiseType;
                visAcc = std::max (visAcc, std::max (std::abs (nz[0]), std::abs (nz[1])));
            }
            const double pre = 1.0 - postMix;
            x[0] += nz[0] * pre; x[1] += nz[1] * pre;

            // ---------- WOBBLE (ligne a retard modulee, chemin sec aligne sur le retard central)
            {
                const double a = amt[1] * enable[1];
                const double fluxW = fluxAmt[1] * fx[1];
                const double wowR = wowRate * (1.0 + 0.35 * fluxW), flR = flutRate * (1.0 + 0.25 * fluxW);
                wowPh += wowR / fs; if (wowPh > 1) wowPh -= 1;
                flutPh += flR / fs; if (flutPh > 1) flutPh -= 1;
                const double wowW = std::min (1.0, 2.0 * (1.0 - wobBal)), flW = std::min (1.0, 2.0 * wobBal);
                const double wowCents = 55.0 * std::pow (a, 1.3) * wowW * (1.0 + 0.5 * fluxW);
                const double flCents = 14.0 * std::pow (a, 1.3) * flW;
                auto swing = [&] (double cents, double rate) { return std::min (wobSwingMs * 0.001, (std::pow (2.0, cents / 1200.0) - 1.0) / (twoPi * std::max (0.05, rate))); };
                const double sw = swing (wowCents, wowR), sf = swing (flCents, flR);
                const double nW = wowNoise.next (wobRng), nWR = wowNoiseR.next (wobRng), nF = flutNoise.next (wobRng), nFR = flutNoiseR.next (wobRng);
                const double rnd = 0.35 + 0.4 * fluxAmt[1];
                double modL = sw * ((1 - rnd) * std::sin (twoPi * wowPh) + rnd * nW) + sf * (0.7 * std::sin (twoPi * flutPh) + 0.3 * nF);
                double modRst = sw * ((1 - rnd) * std::sin (twoPi * wowPh + pi * 0.5) + rnd * nWR) + sf * (0.7 * std::sin (twoPi * flutPh + pi * 0.5) + 0.3 * nFR);
                double modR = lerp (modL, modRst, wobSt);
                const double cen = wobCentreMs * 0.001 * fs;
                const double lim = wobSwingMs * 0.001 * fs;
                const double dL = cen + std::clamp (modL * fs, -lim, lim), dR = cen + std::clamp (modR * fs, -lim, lim);
                visWob = (sw + sf) > 1e-12 ? modL / (sw + sf) * std::min (1.0, 0.15 + 1.2 * a) : 0.0;
                for (int c = 0; c < 2; ++c)
                {
                    wobLine[c].push ((float) x[c]);
                    const double dry = wobLine[c].read (cen);
                    const double wet = wobLine[c].read (c == 0 ? dL : dR);
                    x[c] = lerp (dry, wet, std::clamp (wobMix, 0.0, 1.0));
                }
            }

            // ---------- DISTORT (bande FOCUS, suréchantillonnage 4x, compensation de niveau)
            {
                const double a = amt[2] * enable[2];
                const double driveDb = 34.0 * a + 3.0 * fluxAmt[2] * fx[2] * a;
                const double G = dbToGain (driveDb);
                // compensation automatique lente (300 ms) : le volume du signal sature suit celui du signal d'entree,
                // quel que soit le niveau joue (+2 dB a fond, comme une vraie saturation un peu plus dense)
                const double lift = dbToGain (2.0 * a);
                const double mkCur = typeTrim (distTypeCur), mkNext = typeTrim (distTypeNext);
                const double wetAmt = std::clamp (distMix, 0.0, 1.0) * std::min (1.0, a * 12.0);
                if (distXfade < 1.0) distXfade = std::min (1.0, distXfade + 1.0 / (0.02 * fs));
                for (int c = 0; c < 2; ++c)
                {
                    double lp, bp, hp;
                    distBand[c].tick (x[c], lp, bp, hp);         // passe-haut (lo) puis passe-bas (hi)
                    const double band = distBandHi[c].lp (hp);
                    const double rest = x[c] - band;
                    msIn[c] += msA * (band * band - msIn[c]);
                    { const double ab = std::abs (band); pkIn[c] = ab > pkIn[c] ? ab : pkIn[c] + msA * (ab - pkIn[c]); }
                    const double ceil = std::max (0.02, 1.6 * pkIn[c]);       // plafond des cretes du signal sature
                    const double autoMk = std::clamp (std::sqrt ((msIn[c] + 1e-10) / (msOut[c] + 1e-10)), 0.05, 2.0) * lift;
                    double o[4], orr[4], acc = 0;
                    os[c].up (band, o);
                    restOs[c].up (rest, orr);                    // le reste suit le meme chemin (alignement exact)
                    for (int k = 0; k < 4; ++k)
                    {
                        const double v = G * o[k];
                        const double lo = transfLp[c].process (v);
                        double y = shape (distTypeCur, v, lo) * mkCur;
                        if (distXfade < 1.0) y = lerp (y, shape (distTypeNext, v, lo) * mkNext, distXfade);
                        acc += y * y;
                        const double yw = ceil * std::tanh (y * autoMk / ceil);
                        o[k] = lerp (o[k], yw, wetAmt) + orr[k];
                    }
                    msOut[c] += msA * (acc * 0.25 - msOut[c]);
                    x[c] = dcDist[c].process (os[c].down (o));
                    restOs[c].down (orr);
                }
                if (distXfade >= 1.0 && distTypeCur != distTypeNext) distTypeCur = distTypeNext;
                vis.drive.store ((float) a);
            }

            // ---------- DIGITAL (frequence d'echantillonnage + bits, bande FOCUS, CUT, SMOOTH)
            {
                const double a = amt[3] * enable[3];
                const double fluxD = fluxAmt[3] * fx[3];
                const double rA = a * std::min (1.0, 2.0 * (1.0 - digBal)), bA = a * std::min (1.0, 2.0 * digBal);
                const double rate = fs * std::pow (2.0, -7.2 * rA * (1.0 + 0.15 * fluxD));       // jusqu'a ~ fs/150
                const double bits = 16.0 - 13.0 * bA * (1.0 + 0.1 * fluxD);
                const double q = std::pow (2.0, std::clamp (bits, 2.0, 16.0) - 1.0);
                holdPh += rate / fs;
                const bool take = holdPh >= 1.0;
                if (take) holdPh -= std::floor (holdPh);
                vis.rate.store ((float) (rate / fs)); vis.bits.store ((float) bits);
                const double wetAmt = std::clamp (digMix, 0.0, 1.0) * std::min (1.0, a * 12.0);
                for (int c = 0; c < 2; ++c)
                {
                    double lp, bp, hp;
                    digBand[c].tick (x[c], lp, bp, hp);
                    const double band = digBandHi[c].lp (hp);
                    const double rest = x[c] - band;
                    if (take || rA < 1e-4) holdV[c] = band;
                    double cr = std::round (holdV[c] * q) / q;
                    cr = digSmooth2[c].lp (digSmooth1[c].lp (cr));
                    const double crushedMix = lerp (band, cr, wetAmt);
                    const double outBand = crushedMix + rest * (1.0 - digCut * std::min (1.0, a * 12.0));
                    x[c] = outBand;
                }
            }

            // ---------- SPACE (reverberation FDN 8 lignes, bande FOCUS, PREDELAY, STEREO)
            {
                const double a = amt[4] * enable[4];
                const double fluxS = fluxAmt[4] * fx[4];
                for (int c = 0; c < 2; ++c) preLine[c].push ((float) x[c]);
                if (a > 1e-6 || spaceTail > 1e-7)
                {
                    const double pd = 2.0 + spPre * 0.25 * fs;
                    double in[2] { preLine[0].read (pd), preLine[1].read (pd) };
                    // focus : passe-haut / passe-bas sur l'entree de la reverberation
                    for (int c = 0; c < 2; ++c) in[c] = spHi[c].lp (spLo[c].hp (in[c]));
                    // diffusion d'entree (4 passe-tout)
                    for (int c = 0; c < 2; ++c)
                        for (int k = 0; k < 4; ++k)
                        {
                            const double d = diff[c][k].read (diffLen[c][k]);
                            const double v = in[c] + 0.62 * d;
                            diff[c][k].push ((float) v);
                            in[c] = d - 0.62 * v;
                        }
                    spRtFlux = 1.0 + 0.25 * fluxS;
                    spModPh += 0.31 / fs; if (spModPh > 1) spModPh -= 1;
                    double outs[8], sum = 0;
                    for (int k = 0; k < 8; ++k)
                    {
                        const double mod = (1.0 + 0.6 * fluxAmt[4]) * 0.0009 * fs * std::sin (twoPi * (spModPh + k * 0.125));
                        outs[k] = fdn[k].read (fdnLen[k] + mod + 2.0);
                        fdnDamp[k] += spDampA * (outs[k] - fdnDamp[k]);           // amortissement des aigus
                        outs[k] = fdnDamp[k] * fdnG[k];
                        sum += outs[k];
                    }
                    const double hh = sum * (2.0 / 8.0);                         // matrice de Householder
                    for (int k = 0; k < 8; ++k)
                    {
                        const double injection = (k & 1) ? in[1] : in[0];
                        fdn[k].push ((float) (outs[k] - hh + injection * 0.5 + 1e-20));
                    }
                    double wl = (outs[0] - outs[2] + outs[4] - outs[6]) * 0.55;
                    double wr = (outs[1] - outs[3] + outs[5] - outs[7]) * 0.55;
                    const double mono = 0.5 * (wl + wr);
                    wl = lerp (mono, wl, spSt); wr = lerp (mono, wr, spSt);
                    spaceTail = std::max (std::max (std::abs (wl), std::abs (wr)), spaceTail * 0.99995);
                    // balance sec / reverbere a puissance constante
                    const double th = a * pi * 0.5;
                    const double dryG = std::cos (th), wetG = std::sin (th) * spWetNorm;
                    x[0] = x[0] * dryG + wl * wetG;
                    x[1] = x[1] * dryG + wr * wetG;
                    vis.space.store ((float) std::min (1.0, std::abs (mono) * 4.0));
                }
                else { vis.space.store (0.0f); }
            }

            // ---------- MAGNETIC (usure, scintillement de niveau, decrochages)
            {
                const double a = amt[5] * enable[5];
                const double fluxM = fluxAmt[5] * fx[5];
                const double wearW = std::min (1.0, 2.0 * (1.0 - magBal)), flW = std::min (1.0, 2.0 * magBal);
                const double flHz = 2.5 + 22.0 * magRate * (1.0 + 0.3 * fluxM);
                magPh += flHz / fs; if (magPh > 1) magPh -= 1;
                const bool stereo = magSt > 0.5;
                const double perSec = 3.5 * magDrop * a * (1.0 + 0.5 * fluxM);
                double g[2];
                for (int c = 0; c < 2; ++c)
                {
                    const double wn = wearNoise[c].next (magRng);
                    const double wearDb = -9.0 * a * wearW * (0.5 + 0.5 * wn);                     // 0 a -9 dB, lent
                    const double flDb = -4.0 * a * flW * (0.5 + 0.5 * std::sin (twoPi * magPh + (c ? 0.6 : 0.0) * magSt));
                    const double makeupDb = 0.75 * (4.5 * a * wearW + 2.0 * a * flW);        // perte moyenne en partie rattrapee
                    g[c] = dbToGain (wearDb + flDb + makeupDb);
                    // decrochages : evenements aleatoires (chute, palier, retour) ; en mono, le canal droit suit le gauche
                    if (c == 0 || stereo)
                    {
                        dropTimer[c] -= 1.0;
                        if (dropState[c] == 0)
                        {
                            if (dropTimer[c] <= 0 && perSec > 0 && magRng.unit() < perSec / fs)
                            {
                                dropState[c] = 1;
                                dropDepth[c] = dbToGain (-(10.0 + 26.0 * magRng.unit()) * std::min (1.0, 0.4 + magDrop));
                                dropTimer[c] = (0.03 + 0.18 * magRng.unit()) * fs;
                            }
                        }
                        else if (dropTimer[c] <= 0) { dropState[c] = 0; dropTimer[c] = 0.06 * fs; }
                        const double tgt = dropState[c] == 1 ? dropDepth[c] : 1.0;
                        dropEnv[c] += (tgt - dropEnv[c]) * (dropState[c] == 1 ? dropAtt : dropRel);
                    }
                    else dropEnv[1] = dropEnv[0];
                }
                // mono : modulation de niveau commune (sauf la phase du scintillement)
                const double gm = 0.5 * (g[0] + g[1]);
                const double st = std::clamp (magSt, 0.0, 1.0);
                g[0] = lerp (gm, g[0], st); g[1] = lerp (gm, g[1], st);
                for (int c = 0; c < 2; ++c)
                {
                    const double e = dropEnv[c];
                    g[c] *= e;
                    if (a > 1e-6)
                    {
                        dropLp[c].set (fs, 18000.0 * std::pow (std::max (0.03, e), 0.7), 0.6);
                        x[c] = lerp (x[c], dropLp[c].lp (x[c]), std::min (1.0, a * 4.0)) * g[c];
                    }
                    else { dropLp[c].lp (x[c]); x[c] *= g[c]; }
                }
                visMag[0] = std::min (visMag[0], g[0]); visMag[1] = std::min (visMag[1], g[1]);
            }

            // ---------- EQ (CUT puis TONE), fondu avec l'interrupteur EQ
            {
                for (int c = 0; c < 2; ++c)
                {
                    double y = eqLo1[c].hp (x[c]);
                    y = lerp (y, eqLo2[c].hp (y), loHardMix);
                    double z = eqHi1[c].lp (y);
                    z = lerp (z, eqHi2[c].lp (z), hiHardMix);
                    z = toneMode < 0.5 ? toneHi[c].process (toneLo[c].process (z)) : toneMidF[c].process (z);
                    x[c] = lerp (x[c], z, eqMix);
                }
                loHardMix += std::clamp ((s.lowHard ? 1.0 : 0.0) - loHardMix, -aEn, aEn);
                hiHardMix += std::clamp ((s.highHard ? 1.0 : 0.0) - hiHardMix, -aEn, aEn);
                toneMode = s.toneMid ? 1.0 : 0.0;
            }

            // ---------- NOISE en POST
            x[0] += nz[0] * postMix; x[1] += nz[1] * postMix;

            // ---------- WIDTH, OUTPUT, garde-fou
            {
                const double mid = 0.5 * (x[0] + x[1]), side = 0.5 * (x[0] - x[1]) * width;
                double y[2] { (mid + side) * outG, (mid - side) * outG };
                for (int c = 0; c < 2; ++c)
                {
                    double v = dcOut[c].process (y[c]);
                    if (! std::isfinite (v)) { v = 0; resetPending = true; }
                    const double av = std::abs (v);
                    if (av > 0.977) v = (v > 0 ? 1 : -1) * (0.977 + 0.023 * std::tanh ((av - 0.977) / 0.023));
                    peakOut[c] = std::max (peakOut[c] * 0.9997, av);
                    y[c] = v;
                }
                byMix += std::clamp ((s.bypass ? 1.0 : 0.0) - byMix, -aBy, aBy);
                if (byMix > 0.0)
                {
                    const double dl = wobCentreMs * 0.001 * fs + Oversampler4::latency();
                    y[0] = lerp (y[0], byLine[0].read (dl), byMix);
                    y[1] = lerp (y[1], byLine[1].read (dl), byMix);
                }
                io[0][i] = (float) y[0];
                if (numCh > 1) io[1][i] = (float) y[1];
            }
            if (++visN >= 128)
            {
                const int w = visW & 255;
                vis.noise[w] = (float) visAcc; vis.wobble[w] = (float) visWob;
                vis.magL[w] = (float) visMag[0]; vis.magR[w] = (float) visMag[1];
                ++visW; visN = 0; visAcc = 0; visMag[0] = visMag[1] = 1;
            }
        }
        vis.write.store (visW);
        vis.peakL.store ((float) peakOut[0]); vis.peakR.store ((float) peakOut[1]);
        if (resetPending) { reset(); resetPending = false; }
    }

    // donnees pour les afficheurs (ecrites par le thread audio, lues par l'interface : course sans danger)
    struct Vis
    {
        float noise[256] {}, wobble[256] {}, magL[256] {}, magR[256] {};
        std::atomic<int> write { 0 };
        std::atomic<float> drive { 0 }, rate { 1 }, bits { 16 }, space { 0 }, peakL { 0 }, peakR { 0 };
    } vis;

private:
    // ---------------------------------------------------------------- courbes de DISTORT
    // bruit : RMS mesure une fois par type (graine fixe) -> chaque type sort au niveau voulu
    double noiseNorm[numNoiseTypes] {};
    void calibrateNoise()
    {
        for (int t = 0; t < numNoiseTypes; ++t)
        {
            NoiseGen g; g.prepare (fs, 77);
            double acc = 0; const int n = (int) fs;
            for (int i = 0; i < n; ++i) { double l, r; g.next (t, l, r); if (i > n / 10) acc += l * l + r * r; }
            const double rms = std::sqrt (acc / (2.0 * n * 0.9));
            noiseNorm[t] = 0.1 / std::max (1e-6, rms);                 // 0,1 = -20 dBFS RMS
        }
    }
    // niveau a 100 % (x 0,1 RMS) : souffles plus presents, craquements et ronflements plus discrets
    static double noiseLevel (int t)
    {
        static const double lv[numNoiseTypes] = { 0.9, 1.0, 1.4, 1.2, 1.5, 1.4, 1.3, 1.1, 1.1, 1.2, 1.3, 1.1, 0.9, 1.2, 1.0, 1.2 };
        return lv[std::clamp (t, 0, numNoiseTypes - 1)];
    }

    static double typeTrim (int t)
    {
        static const double tr[numDistTypes] = { 1.10, 1.0, 0.92, 1.0, 0.95, 0.85 };
        return tr[std::clamp (t, 0, numDistTypes - 1)];
    }
    // x : signal amplifie ; lo : son grave (passe-bas 180 Hz, pour TRANSFORMER)
    static inline double shape (int type, double x, double lo)
    {
        switch (type)
        {
            case 0:  // TUBE : asymetrique (2e harmonique), polarisation ; DC retire ensuite
            {
                constexpr double b = 0.22;
                return std::tanh (x + b) - 0.21651806;            // tanh (0.22)
            }
            case 1:  // TUBEPAIR : push-pull symetrique, saturation douce
                return x / std::pow (1.0 + std::pow (std::abs (x), 2.5), 0.4);
            case 2:  // TRANSFORMER : sature d'abord dans le grave, coude progressif
                return std::tanh ((x + 0.8 * lo) * 0.75) * 1.05 - 0.42 * std::tanh (lo * 0.6);
            case 3:  // SPEAKER : membrane en fin de course, asymetrique, crachotements
            {
                const double v = x >= 0 ? std::tanh (x * 1.2) : -std::pow (std::tanh (-x * 0.9), 0.7) * 0.85;
                const double ax = std::abs (x);
                const double rattle = ax > 0.9 ? 0.16 * std::sin (x * 9.0) * std::min (1.0, (ax - 0.9) * 2.0) : 0.0;
                return v + rattle;
            }
            case 4:  // SHAPER : cubique douce puis ecretage net
            {
                const double v = std::clamp (x * 0.66, -1.0, 1.0);
                return 1.5 * v - 0.5 * v * v * v;
            }
            default: // FOLDBACK : repliement sinus (fuzz synthe)
                return std::sin (std::clamp (x, -14.0, 14.0) * 0.5 * pi / (1.0 + 0.12 * std::abs (x)));
        }
    }

    void updateCoefs()
    {
        for (int c = 0; c < 2; ++c)
        {
            distBand[c].set (fs, std::clamp (distLo, 20.0, 18000.0), 0.6);
            distBandHi[c].set (fs, std::clamp (distHi, 40.0, 20000.0), 0.6);
            digBand[c].set (fs, std::clamp (digLo, 20.0, 18000.0), 0.6);
            digBandHi[c].set (fs, std::clamp (digHi, 40.0, 20000.0), 0.6);
            const double rate = fs * std::pow (2.0, -7.2 * amt[3] * enable[3] * std::min (1.0, 2.0 * (1.0 - digBal)));
            const double smF = std::exp (lerp (std::log (20000.0), std::log (std::max (150.0, rate * 0.45)), std::clamp (digSm, 0.0, 1.0)));
            digSmooth1[c].set (fs, smF, 0.55); digSmooth2[c].set (fs, smF, 1.3);
            spLo[c].set (fs, std::clamp (spLoF, 20.0, 15000.0), 0.6);
            spHi[c].set (fs, std::clamp (spHiF, 200.0, 20000.0), 0.6);
            eqLo1[c].set (fs, lowCut, 0.7071); eqLo2[c].set (fs, lowCut, 0.7071);
            eqHi1[c].set (fs, highCut, 0.7071); eqHi2[c].set (fs, highCut, 0.7071);
            transfLp[c].setFreq (fs * 4.0, 180.0);
        }
        const double tdb = 9.0 * tone;
        for (int c = 0; c < 2; ++c)
        {
            toneLo[c].lowShelf (fs, 700.0, -tdb); toneHi[c].highShelf (fs, 1400.0, tdb);
            toneMidF[c].peak (fs, 1000.0, 0.6, tdb);
        }
        const double ndb = 10.0 * noiseTone;
        for (int c = 0; c < 2; ++c) noiseTiltSet (c, ndb);
        spDampA = 1.0 - std::exp (-twoPi * std::clamp (spHiF * 0.7, 1500.0, 12000.0) / fs);
        const double rt = 0.25 * std::pow (48.0, std::clamp (spDecay, 0.0, 1.0)) * spRtFlux;      // 0,25 s a 12 s
        for (int k = 0; k < 8; ++k) fdnG[k] = std::pow (10.0, -3.0 * (fdnLen[k] / fs) / rt);
        spWetNorm = 2.4 * std::sqrt (1.7 / rt);
        dropAtt = 1.0 - std::exp (-1.0 / (0.006 * fs)); dropRel = 1.0 - std::exp (-1.0 / (0.045 * fs));
    }

    // tilt du bruit : shelving grave et aigu opposes (Biquad recalcule lentement : changements doux)
    void noiseTiltSet (int c, double db) { noiseTiltLo[c].lowShelf (fs, 600.0, -db); noiseTiltHi[c].highShelf (fs, 1600.0, db); }

    void snapAll (const Settings& s, double M)
    {
        for (int m = 0; m < 6; ++m) { amt[m] = std::clamp (s.amount[m], 0.0, 1.0) * M; enable[m] = s.on[m] ? 1 : 0; fluxAmt[m] = s.flux[m]; }
        inG = dbToGain (s.inputDb * M); outG = dbToGain (s.outputDb * M); width = 1.0 + (s.width - 1.0) * M;
        lowCut = std::exp (lerp (std::log (20.0), std::log (std::clamp (s.lowCut, 20.0, 20000.0)), M));
        highCut = std::exp (lerp (std::log (20000.0), std::log (std::clamp (s.highCut, 20.0, 20000.0)), M));
        tone = s.tone * M; eqMix = s.eqOn ? 1 : 0; loHardMix = s.lowHard ? 1 : 0; hiHardMix = s.highHard ? 1 : 0;
        noiseTone = s.noiseTone; noiseFollow = s.noiseFollow; noiseDuck = s.noiseDuck; postMix = s.noisePost ? 1 : 0;
        noiseTypeCur = s.noiseType; distTypeCur = distTypeNext = s.distType; distXfade = 1.0;
        wobBal = s.wobBalance; wowRate = s.wowRate; flutRate = s.flutterRate; wobMix = s.wobMix; wobSt = s.wobStereo ? 1 : 0;
        distLo = s.distLo; distHi = s.distHi; distMix = s.distMix;
        digBal = s.digBalance; digLo = s.digLo; digHi = s.digHi; digSm = s.digSmooth; digMix = s.digMix; digCut = s.digCut ? 1 : 0;
        spDecay = s.spaceDecay; spLoF = s.spaceLo; spHiF = s.spaceHi; spPre = s.spacePredelay; spSt = s.spaceStereo ? 1 : 0;
        magBal = s.magBalance; magRate = s.magRate; magDrop = s.magDropouts; magSt = s.magStereo ? 1 : 0;
        toneMode = s.toneMid ? 1 : 0;
        byMix = s.bypass ? 1 : 0;
        updateCoefs();
    }

    double fs = 48000; bool prepared = false, first = true, resetPending = false;
    DelayLine byLine[2]; double byMix = 0;
    int coefTick = 0;
    // etats lisses
    double amt[6] {}, enable[6] {}, fluxAmt[6] {}, fx[6] {};
    double inG = 1, outG = 1, width = 1, lowCut = 20, highCut = 20000, tone = 0, eqMix = 1, loHardMix = 0, hiHardMix = 0, toneMode = 0;
    double noiseTone = 0, noiseFollow = 0, noiseDuck = 0, postMix = 0, noiseTypeFade = 0; int noiseTypeCur = 0;
    double wobBal = 0.5, wowRate = 1, flutRate = 10, wobMix = 1, wobSt = 0;
    double distLo = 20, distHi = 20000, distMix = 1, distXfade = 1; int distTypeCur = 0, distTypeNext = 0;
    double digBal = 0.5, digLo = 20, digHi = 20000, digSm = 0, digMix = 1, digCut = 0;
    double spDecay = 0.5, spLoF = 20, spHiF = 20000, spPre = 0, spSt = 1, spaceTail = 0, spModPh = 0, spDampA = 0.5;
    double magBal = 0.5, magRate = 0.5, magDrop = 0, magSt = 0;
    // modules
    NoiseGen noise;
    Env envFollow, envDuck;
    Biquad noiseTiltLo[2], noiseTiltHi[2];
    DelayLine wobLine[2];
    Drift wowNoise, wowNoiseR, flutNoise, flutNoiseR;
    Rng wobRng { 5 }, fluxRng { 9 }, magRng { 13 };
    double wowPh = 0, flutPh = 0;
    Svf distBand[2], distBandHi[2];
    Oversampler4 os[2], restOs[2];
    OnePole transfLp[2];
    DcBlock dcDist[2], dcOut[2];
    double msIn[2] {}, msOut[2] {}, pkIn[2] {}, msA = 0.0001;
    Svf digBand[2], digBandHi[2], digSmooth1[2], digSmooth2[2];
    double holdPh = 0, holdV[2] {};
    DelayLine preLine[2], fdn[8], diff[2][4];
    double fdnLen[8] {}, fdnDamp[8] {}, fdnG[8] {}, diffLen[2][4] {}, spRtFlux = 1, spWetNorm = 2.4;
    Svf spLo[2], spHi[2];
    Drift wearNoise[2];
    double magPh = 0, dropEnv[2] { 1, 1 }, dropDepth[2] { 1, 1 }, dropTimer[2] {}, dropAtt = 0.01, dropRel = 0.001; int dropState[2] {};
    Svf dropLp[2];
    Svf eqLo1[2], eqLo2[2], eqHi1[2], eqHi2[2];
    Biquad toneLo[2], toneHi[2], toneMidF[2];
    Drift fluxSlow[6], fluxFast[6];
    double peakOut[2] {};
    int visW = 0, visN = 0;
    double visAcc = 0, visWob = 0, visMag[2] { 1, 1 };
};
} // namespace patina
