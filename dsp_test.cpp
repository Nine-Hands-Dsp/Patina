// Test du moteur de Patina (sans JUCE) : stabilite, niveaux, craquements, saturation, NaN, automation brutale.
#include "PatinaEngine.h"
#include <cstdio>
#include <chrono>
using namespace patina;

struct Stats { double rmsIn = 0, rmsOut = 0, peak = 0, maxJump = 0; bool finite = true; };

// signal de test : accord de guitare (3 sinus) a -18 dBFS RMS environ, + caisse claire toutes les 0,5 s
static bool sineOnly = false;
static void makeInput (std::vector<float>& L, std::vector<float>& R, double fs, double amp)
{
    Rng r (3);
    if (sineOnly) { for (size_t i = 0; i < L.size(); ++i) L[i] = R[i] = (float) (amp * std::sin (twoPi * 220.0 * i / fs)); return; }
    for (size_t i = 0; i < L.size(); ++i)
    {
        const double t = i / fs;
        double v = amp * (std::sin (twoPi * 110 * t) + 0.6 * std::sin (twoPi * 164.8 * t) + 0.4 * std::sin (twoPi * 246.9 * t)) / 2.0;
        const double tp = std::fmod (t, 0.5);
        v += amp * 1.5 * r.uni() * std::exp (-tp * 40.0);
        L[i] = (float) v; R[i] = (float) (v * 0.9);
    }
}

static double gFs = 48000;
static Stats run (Settings st, double amp, double seconds = 3.0, bool automate = false, int toggleModule = -1)
{
    const double fs = gFs; const int B = 256; const int N = (int) (fs * seconds);
    Engine e; e.prepare (fs, B);
    std::vector<float> L (N), R (N); makeInput (L, R, fs, amp);
    std::vector<float> inL = L;
    Stats s; double prev = 0;
    for (int p = 0; p < N; p += B)
    {
        const int n = std::min (B, N - p);
        Settings cur = st;
        if (automate)
        {
            const double t = (double) p / fs;
            cur.magnitude = 0.5 + 0.5 * std::sin (t * 9.0);
            for (int m = 0; m < 6; ++m) cur.amount[m] = std::fmod (t * (1.3 + 0.4 * m), 1.0);
            cur.distType = (p / 9000) % numDistTypes; cur.noiseType = (p / 7000) % numNoiseTypes;
            cur.lowCut = 20 + 900 * (0.5 + 0.5 * std::sin (t * 5)); cur.highCut = 2000 + 18000 * (0.5 + 0.5 * std::cos (t * 4));
            cur.digSmooth = 0.5 + 0.5 * std::sin (t * 3); cur.spaceDecay = 0.5 + 0.5 * std::sin (t * 2);
            cur.wobStereo = ((p / 12000) & 1) != 0; cur.lowHard = ((p / 15000) & 1) != 0; cur.toneMid = ((p / 20000) & 1) != 0;
        }
        if (toggleModule >= 0) cur.on[toggleModule] = ((p / 6000) & 1) != 0;
        float* io[2] { L.data() + p, R.data() + p };
        e.process (io, 2, n, cur);
    }
    const int skip = (int) (0.3 * fs);
    for (int i = skip; i < N; ++i)
    {
        for (float v : { L[i], R[i] }) if (! std::isfinite (v)) s.finite = false;
        s.rmsIn += (double) inL[i] * inL[i]; s.rmsOut += (double) L[i] * L[i];
        s.peak = std::max (s.peak, (double) std::max (std::abs (L[i]), std::abs (R[i])));
        // craquement : derivee seconde de la sortie (un clic la fait bondir)
        const double d2 = std::abs (L[i] - 2 * L[i - 1] + L[i - 2]);
        s.maxJump = std::max (s.maxJump, d2);
        (void) prev;
    }
    s.rmsIn = 10 * std::log10 (s.rmsIn / (N - skip) + 1e-30); s.rmsOut = 10 * std::log10 (s.rmsOut / (N - skip) + 1e-30);
    return s;
}

int main()
{
    int fails = 0;
    auto line = [&] (const char* name, const Stats& s, bool ok)
    {
        std::printf ("%-38s in %6.1f  out %6.1f  gain %+5.1f dB  peak %5.3f  d2 %6.4f  %s\n",
                     name, s.rmsIn, s.rmsOut, s.rmsOut - s.rmsIn, s.peak, s.maxJump, ok ? "ok" : "<<< ECHEC");
        if (! ok) ++fails;
    };
    Settings base; for (auto& a : base.amount) a = 0; for (auto& f : base.flux) f = 0;

    std::printf ("== niveaux (accord + caisse claire, -19 dBFS RMS) ==\n");
    { auto s = run (base, 0.25); line ("tout a zero (transparent)", s, s.finite && std::abs (s.rmsOut - s.rmsIn) < 0.3); }
    for (int m = 1; m < 6; ++m)
        for (double a : { 0.5, 1.0 })
        {
            Settings st = base; st.amount[m] = a; st.flux[m] = 0.5; if (m == 5) st.magDropouts = 0.5;
            char nm[64]; std::snprintf (nm, sizeof nm, "module %d a %.0f %%", m, a * 100);
            auto s = run (st, 0.25);
            line (nm, s, s.finite && s.peak <= 1.0 && std::abs (s.rmsOut - s.rmsIn) < 4.5);
        }
    for (int t = 0; t < numDistTypes; ++t)
        for (double amp : { 0.06, 0.25, 0.7 })
        {
            Settings st = base; st.amount[2] = 1.0; st.distType = t;
            char nm[64]; std::snprintf (nm, sizeof nm, "DISTORT %s x%.2f", distTypeName (t), amp);
            auto s = run (st, amp, 2.0);
            line (nm, s, s.finite && s.peak <= 1.0 && s.rmsOut - s.rmsIn < 9.0 && s.rmsOut - s.rmsIn > -8.0);
        }
    std::printf ("== bruits a 100 %% (sans signal) ==\n");
    for (int t = 0; t < numNoiseTypes; ++t)
    {
        Settings st = base; st.amount[0] = 1.0; st.noiseType = t;
        const auto r = run (st, 0.0, 2.0);
        const bool ok = r.finite && r.rmsOut < -14.0 && r.rmsOut > -32.0 && r.peak < 0.98;
        std::printf ("  %-12s %6.1f dBFS RMS, crete %5.3f  %s\n", noiseTypeName (t), r.rmsOut, r.peak, ok ? "ok" : "<<< ECHEC");
        if (! ok) ++fails;
    }
    std::printf ("== craquements (sinus 220 Hz, derivee seconde comparee a l'etat stable) ==\n");
    sineOnly = true;
    for (int m = 0; m < 6; ++m)
    {
        Settings st = base; st.amount[m] = 0.8; if (m == 5) st.magDropouts = 0;
        Settings off = st; off.on[m] = false;
        const auto ref1 = run (st, 0.25, 2.0), ref2 = run (off, 0.25, 2.0), tog = run (st, 0.25, 3.0, false, m);
        const double lim = std::max (ref1.maxJump, ref2.maxJump) * 1.6 + 0.002;
        char nm[64]; std::snprintf (nm, sizeof nm, "interrupteur module %d", m);
        line (nm, tog, tog.finite && tog.maxJump <= lim);
    }
    {
        Settings st = base; st.amount[1] = 0.7; st.amount[4] = 0.4; st.amount[5] = 0.6;
        const auto ref = run (st, 0.25, 2.0);
        Settings at = st; at.amount[2] = 0; at.amount[3] = 0;
        const auto s = run (at, 0.25, 6.0, true);
        line ("automation brutale (tous modules)", s, s.finite && s.peak <= 1.0);
        (void) ref;
    }
    sineOnly = false;
    std::printf ("== SPACE : DECAY extremes, a fond ==\n");
    for (double d : { 0.0, 0.5, 1.0 })
        for (double a : { 0.5, 1.0 })
        {
            Settings st = base; st.amount[4] = a; st.spaceDecay = d;
            char nm[64]; std::snprintf (nm, sizeof nm, "SPACE decay %.0f %% quantite %.0f %%", d * 100, a * 100);
            auto s = run (st, 0.25, 4.0);
            line (nm, s, s.finite && s.peak <= 1.0 && std::abs (s.rmsOut - s.rmsIn) < 6.0);
        }
    std::printf ("== autres frequences d'echantillonnage (tout a 70 %%) ==\n");
    for (double fsx : { 44100.0, 96000.0, 192000.0 })
    {
        gFs = fsx;
        Settings st = base; for (auto& a : st.amount) a = 0.7; for (auto& f : st.flux) f = 0.5; st.magDropouts = 0.5;
        char nm[64]; std::snprintf (nm, sizeof nm, "fs %.0f Hz", fsx);
        auto s = run (st, 0.25, 2.0);
        line (nm, s, s.finite && s.peak <= 1.0 && std::abs (s.rmsOut - s.rmsIn) < 6.0);
    }
    gFs = 48000;
    {
        Settings st = base; for (auto& a : st.amount) a = 1.0; for (auto& f : st.flux) f = 1.0; st.magDropouts = 1; st.inputDb = 18; st.outputDb = 18;
        auto s = run (st, 0.9);
        line ("tout a fond, IN/OUT +18 dB", s, s.finite && s.peak <= 1.0);
    }
    {
        Settings st = base; for (auto& a : st.amount) a = 0.7; for (auto& f : st.flux) f = 0.5;
        const auto t0 = std::chrono::steady_clock::now();
        run (st, 0.25, 10.0);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("CPU : 10 s de stereo en %.2f s (%.1f %% d'un coeur)\n", sec, sec * 10.0);
    }
    std::printf ("== BYPASS : sortie = entree retardee de la latence, sans clic ==\n");
    {
        // tout a zero, EQ coupe : la sortie traitee et la sortie contournee doivent avoir le meme retard
        sineOnly = false;
        const double fs = 48000; const int N = (int) fs * 2;
        std::vector<float> a (N), b (N), c (N), d (N), in (N), in2 (N);
        makeInput (in, in2, fs, 0.25);
        Settings st = base; st.eqOn = false; Settings by = st; by.bypass = true;
        Engine e1, e2; e1.prepare (fs, 256); e2.prepare (fs, 256);
        a = in; b = in; c = in; d = in;
        for (int p = 0; p < N; p += 256)
        {
            float* io1[2] { a.data() + p, b.data() + p }; e1.process (io1, 2, std::min (256, N - p), st);
            float* io2[2] { c.data() + p, d.data() + p }; e2.process (io2, 2, std::min (256, N - p), by);
        }
        // meilleur decalage (le chemin traite garde la petite rotation de phase des filtres EQ / anti-continu)
        int bestLag = 99; double best = 1e9;
        for (int lag = -6; lag <= 6; ++lag)
        {
            double acc = 0;
            for (int i = (int) (0.3 * fs); i < N - 8; ++i) { const double df = a[i] - c[i + lag]; acc += df * df; }
            if (acc < best) { best = acc; bestLag = lag; }
        }
        const bool ok = bestLag == 0;
        std::printf ("  decalage traite / contourne : %d echantillon(s)  %s\n", bestLag, ok ? "ok" : "<<< ECHEC");
        if (! ok) ++fails;
        sineOnly = true;
        // bascule bypass toutes les 125 ms, modules actifs : aucun clic
        Settings fx = base; fx.amount[2] = 0.8; fx.amount[4] = 0.5;
        const auto ref = run (fx, 0.25, 2.0);
        Engine e3; e3.prepare (fs, 256);
        std::vector<float> L (N), R (N); makeInput (L, R, fs, 0.25);
        double mj = 0;
        for (int p = 0; p < N; p += 256)
        {
            Settings cur = fx; cur.bypass = ((p / 6000) & 1) != 0;
            float* io[2] { L.data() + p, R.data() + p }; e3.process (io, 2, std::min (256, N - p), cur);
        }
        for (int i = (int) (0.3 * fs); i < N; ++i) mj = std::max (mj, (double) std::abs (L[i] - 2 * L[i - 1] + L[i - 2]));
        const bool ok2 = mj <= ref.maxJump * 1.6 + 0.002;
        std::printf ("  bascule du bypass : d2 %.4f (ref %.4f)  %s\n", mj, ref.maxJump, ok2 ? "ok" : "<<< ECHEC");
        if (! ok2) ++fails;
        sineOnly = false;
    }
    { Engine e; e.prepare (48000, 256); std::printf ("latence : %d echantillons\n", e.latencySamples()); }
    std::printf (fails ? "\n%d ECHEC(S)\n" : "\nTOUT EST OK\n", fails);
    return fails ? 1 : 0;
}
