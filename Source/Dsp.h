#pragma once
#include "Project.h"

//==============================================================================
// 트랙 이펙터 체인: 게이트 → 드라이브 → 캐비닛 → EQ → 컴프 → 코러스 → 딜레이 → 리버브
class FxChain
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        const dsp::ProcessSpec spec { sr, (uint32) maxBlock, 2 };
        for (auto* f : allFilters())
        {
            f->state = dsp::IIR::Coefficients<float>::makeAllPass (sr, 1000.0f);
            f->prepare (spec);
        }
        os = std::make_unique<dsp::Oversampling<float>> (2, 2, dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
        os->initProcessing ((size_t) maxBlock);
        comp.prepare (spec); comp.setAttack (6.0f); comp.setRelease (160.0f);
        chorus.prepare (spec); chorus.setCentreDelay (7.0f); chorus.setFeedback (0.0f);
        reverb.prepare (spec);
        dl.setSize (2, (int) (sr * 2.1) + 4); dl.clear(); dlPos = 0; dlLp[0] = dlLp[1] = 0;
        dlTimeSm.reset (sr, 0.08); dlTimeSm.setCurrentAndTargetValue (0.35f * (float) sr);
        os2 = std::make_unique<dsp::Oversampling<float>> (2, 2, dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
        os2->initProcessing ((size_t) maxBlock);
        phaser.prepare (spec); phaser.setCentreFrequency (900.0f);
        fl.setSize (2, (int) (sr * 0.02) + 4); fl.clear(); flPos = 0; flPh = 0; trPh = 0;
        for (auto& o : oct) o = {};
        for (auto& w : wah) w = {};
        cache.fill (-12345.0f);
        gateEnv = 0; gateGain = 1; gateHold = 0;
    }

    void process (AudioBuffer<float>& b, int n, const FxParams& p)
    {
        updateCoefficients (p);
        auto block = dsp::AudioBlock<float> (b).getSubBlock (0, (size_t) n);
        dsp::ProcessContextReplacing<float> ctx (block);
        auto* L = b.getWritePointer (0);
        auto* R = b.getWritePointer (1);

        if (p.on (gateOn))
        {
            const float th = Decibels::decibelsToGain (p[gateThr]);
            const int hold = (int) (sr * 0.05);
            const float envFall = (float) std::exp (-1.0 / (sr * 0.03));
            for (int i = 0; i < n; ++i)
            {
                const float m = jmax (std::abs (L[i]), std::abs (R[i]));
                gateEnv = jmax (m, gateEnv * envFall);
                if (gateEnv > th) gateHold = hold; else if (gateHold > 0) --gateHold;
                const float tg = gateHold > 0 ? 1.0f : 0.0f;
                gateGain += (tg - gateGain) * (tg > gateGain ? 0.02f : 0.0008f);
                L[i] *= gateGain; R[i] *= gateGain;
            }
        }

        if (p.on (octOn))
        {
            const float a1 = 1.0f - (float) std::exp (-2.0 * MathConstants<double>::pi * 700.0 / sr);
            const float a2 = 1.0f - (float) std::exp (-2.0 * MathConstants<double>::pi * 1200.0 / sr);
            const float envA = 1.0f - (float) std::exp (-1.0 / (sr * 0.01));
            const float subL = p[octSub] * 1.6f, dryL = p[octDry];
            for (int c = 0; c < 2; ++c)
            {
                auto& o = oct[(size_t) c];
                float* d = c == 0 ? L : R;
                for (int i = 0; i < n; ++i)
                {
                    const float x = d[i];
                    o.lp1 += (x - o.lp1) * a1; o.lp2 += (o.lp1 - o.lp2) * a1;
                    o.env += (std::abs (x) - o.env) * envA;
                    const float hy = o.env * 0.15f + 1e-4f;
                    if (! o.high && o.lp2 > hy) { o.high = true; o.flip = ! o.flip; }
                    else if (o.high && o.lp2 < -hy) o.high = false;
                    o.sub += ((o.flip ? 1.0f : -1.0f) * o.env - o.sub) * a2;
                    d[i] = x * dryL + o.sub * subL;
                }
            }
        }

        if (p.on (wahOn))
        {
            const float atkA = 1.0f - (float) std::exp (-1.0 / (sr * 0.004)), relA = 1.0f - (float) std::exp (-1.0 / (sr * 0.12));
            const float pos0 = p[wahPos], sens = p[wahSens], k = 1.0f / (1.5f + p[wahQ] * 9.0f);
            for (int c = 0; c < 2; ++c)
            {
                auto& w = wah[(size_t) c];
                float* d = c == 0 ? L : R;
                for (int i = 0; i < n; ++i)
                {
                    const float x = d[i], ax = std::abs (x);
                    w.env += (ax - w.env) * (ax > w.env ? atkA : relA);
                    if ((i & 15) == 0)
                    {
                        const float pos = jlimit (0.0f, 1.0f, pos0 + sens * w.env * 5.0f);
                        const double fc = 350.0 * std::pow (2200.0 / 350.0, (double) pos);
                        w.g = (float) std::tan (MathConstants<double>::pi * fc / sr); w.k = k;
                    }
                    const float a1 = 1.0f / (1.0f + w.g * (w.g + w.k)), a2 = w.g * a1, a3 = w.g * a2;
                    const float v3 = x - w.ic2, v1 = a1 * w.ic1 + a2 * v3, v2 = w.ic2 + a2 * w.ic1 + a3 * v3;
                    w.ic1 = 2 * v1 - w.ic1; w.ic2 = 2 * v2 - w.ic2;
                    d[i] = v1 * w.k * 2.5f + v2 * 0.2f;
                }
            }
        }

        if (p.on (fzOn))
        {
            const float gIn = p[fzGain];
            block.multiplyBy (1.0f + gIn * gIn * 300.0f);
            auto up = os2->processSamplesUp (block);
            for (size_t ch = 0; ch < up.getNumChannels(); ++ch)
            {
                auto* d = up.getChannelPointer (ch);
                for (size_t i = 0; i < up.getNumSamples(); ++i)
                {
                    const float x = d[i];
                    d[i] = x > 0 ? jmin (1.0f, std::tanh (x * 1.5f)) : 0.55f * std::tanh (x * 3.0f);   // 비대칭 하드 클리핑
                }
            }
            os2->processSamplesDown (block);
            fzHp.process (ctx); fzLp.process (ctx);
            block.multiplyBy (p[fzLvl] * 0.9f);
        }

        if (p.on (drvOn))
        {
            drvHp.process (ctx);
            const float a = p[drvAmt];
            block.multiplyBy (1.0f + a * a * 90.0f);
            auto up = os->processSamplesUp (block);
            const float k = std::tanh (0.15f), norm = 1.0f / std::tanh (2.2f);
            for (size_t ch = 0; ch < up.getNumChannels(); ++ch)
            {
                auto* d = up.getChannelPointer (ch);
                for (size_t i = 0; i < up.getNumSamples(); ++i)
                    d[i] = (std::tanh (2.2f * jlimit (-4.0f, 4.0f, d[i]) + 0.15f) - k) * norm;
            }
            os->processSamplesDown (block);
            drvLp.process (ctx);
            block.multiplyBy (p[drvLvl] * 0.9f);
        }

        if (p.on (cabOn)) { cabHp.process (ctx); cabLo.process (ctx); cabPk.process (ctx); cabL1.process (ctx); cabL2.process (ctx); }
        if (p.on (eqOn))  { eqLo.process (ctx); eqMd.process (ctx); eqHi.process (ctx); }

        if (p.on (cmpOn))
        {
            comp.setThreshold (p[cmpThr]); comp.setRatio (jmax (1.0f, p[cmpRatio]));
            comp.process (ctx);
            block.multiplyBy (Decibels::decibelsToGain (p[cmpMakeup]));
        }

        if (p.on (phOn))
        {
            phaser.setRate (p[phRate]); phaser.setDepth (p[phDepth]); phaser.setFeedback (p[phFb]); phaser.setMix (p[phMix]);
            phaser.process (ctx);
        }

        if (p.on (flOn))
        {
            const int len = fl.getNumSamples();
            const double inc = (double) p[flRate] / sr;
            const float depth = p[flDepth], fb = p[flFb], mix = p[flMix];
            for (int i = 0; i < n; ++i)
            {
                for (int c = 0; c < 2; ++c)
                {
                    const double ph = flPh + (c ? 0.25 : 0.0);
                    const float lfo = 0.5f + 0.5f * (float) std::sin (MathConstants<double>::twoPi * ph);
                    const float dsmp = (float) ((0.0007 + depth * 0.0045 * lfo) * sr);
                    float rp = (float) flPos - dsmp; while (rp < 0) rp += (float) len;
                    const int i0 = (int) rp, i1 = (i0 + 1) % len; const float fr = rp - (float) i0;
                    auto* d = fl.getWritePointer (c);
                    float* x = c == 0 ? L : R;
                    const float y = d[i0] + (d[i1] - d[i0]) * fr;
                    d[flPos] = x[i] + y * fb;
                    x[i] = (x[i] + y * mix) / (1.0f + mix * 0.5f);
                }
                flPos = (flPos + 1) % len;
                flPh += inc; if (flPh >= 1) flPh -= 1;
            }
        }

        if (p.on (chOn))
        {
            chorus.setRate (p[chRate]); chorus.setDepth (p[chDepth]); chorus.setMix (p[chMix]);
            chorus.process (ctx);
        }

        if (p.on (trOn))
        {
            const double inc = (double) p[trRate] / sr;
            const float depth = p[trDepth];
            for (int i = 0; i < n; ++i)
            {
                const float g = 1.0f - depth * (0.5f + 0.5f * (float) std::sin (MathConstants<double>::twoPi * trPh));
                L[i] *= g; R[i] *= g;
                trPh += inc; if (trPh >= 1) trPh -= 1;
            }
        }

        if (p.on (dlOn))
        {
            dlTimeSm.setTargetValue (p[dlTime] * (float) sr);
            const float fb = p[dlFb], mix = p[dlMix];
            const int len = dl.getNumSamples();
            const float lpA = (float) std::exp (-2.0 * MathConstants<double>::pi * 3500.0 / sr);
            for (int i = 0; i < n; ++i)
            {
                const float dsmp = dlTimeSm.getNextValue();
                float rp = (float) dlPos - dsmp; while (rp < 0) rp += (float) len;
                const int i0 = (int) rp, i1 = (i0 + 1) % len; const float fr = rp - (float) i0;
                for (int ch = 0; ch < 2; ++ch)
                {
                    auto* d = dl.getWritePointer (ch);
                    float* x = ch == 0 ? L : R;
                    const float y = d[i0] + (d[i1] - d[i0]) * fr;
                    dlLp[ch] = y + (dlLp[ch] - y) * lpA;
                    d[dlPos] = x[i] + dlLp[ch] * fb;
                    x[i] += dlLp[ch] * mix;
                }
                dlPos = (dlPos + 1) % len;
            }
        }

        if (p.on (rvOn))
        {
            Reverb::Parameters rp;
            rp.roomSize = 0.3f + p[rvSize] * 0.68f; rp.damping = 0.45f; rp.wetLevel = p[rvMix]; rp.dryLevel = 1.0f; rp.width = 1.0f;
            reverb.setParameters (rp);
            reverb.process (ctx);
        }
    }

private:
    using Filt = dsp::ProcessorDuplicator<dsp::IIR::Filter<float>, dsp::IIR::Coefficients<float>>;
    using AC = dsp::IIR::ArrayCoefficients<float>;

    std::vector<Filt*> allFilters() { return { &drvHp, &drvLp, &cabHp, &cabLo, &cabPk, &cabL1, &cabL2, &eqLo, &eqMd, &eqHi, &fzHp, &fzLp }; }

    bool changed (int slot, float v) { if (exactlyEqual (cache[(size_t) slot], v)) return false; cache[(size_t) slot] = v; return true; }

    void updateCoefficients (const FxParams& p)
    {
        if (changed (0, 1.0f))
        {
            *drvHp.state = AC::makeHighPass (sr, 80.0f, 0.7f);
            *cabHp.state = AC::makeHighPass (sr, 90.0f, 0.7f);
            *cabLo.state = AC::makePeakFilter (sr, 120.0f, 1.0f, Decibels::decibelsToGain (3.0f));
            *cabPk.state = AC::makePeakFilter (sr, 2200.0f, 1.2f, Decibels::decibelsToGain (2.0f));
            *fzHp.state = AC::makeHighPass (sr, 40.0f, 0.7f);
        }
        if (changed (6, p[fzTone])) *fzLp.state = AC::makeLowPass (sr, (float) jmin (sr * 0.45, 600.0 * std::pow (10.0, (double) p[fzTone])), 0.7f);
        if (changed (1, p[drvTone])) *drvLp.state = AC::makeLowPass (sr, (float) jmin (sr * 0.45, 900.0 * std::pow (10.0, (double) p[drvTone])), 0.7f);
        if (changed (2, p[cabBright]))
        {
            const float f = 2500.0f + p[cabBright] * 4500.0f;
            *cabL1.state = AC::makeLowPass (sr, f, 0.8f);
            *cabL2.state = AC::makeLowPass (sr, f, 0.6f);
        }
        if (changed (3, p[eqLow]))  *eqLo.state = AC::makeLowShelf (sr, 120.0f, 0.7f, Decibels::decibelsToGain (p[eqLow]));
        if (changed (4, p[eqMid] * 10000.0f + p[eqMidF])) *eqMd.state = AC::makePeakFilter (sr, p[eqMidF], 0.9f, Decibels::decibelsToGain (p[eqMid]));
        if (changed (5, p[eqHigh])) *eqHi.state = AC::makeHighShelf (sr, 3200.0f, 0.7f, Decibels::decibelsToGain (p[eqHigh]));
    }

    struct OctState { float lp1 = 0, lp2 = 0, env = 0, sub = 0; bool high = false, flip = false; };
    struct WahState { float env = 0, ic1 = 0, ic2 = 0, g = 0.1f, k = 0.3f; };
    std::array<OctState, 2> oct;
    std::array<WahState, 2> wah;
    std::unique_ptr<dsp::Oversampling<float>> os2;
    Filt fzHp, fzLp;
    dsp::Phaser<float> phaser;
    AudioBuffer<float> fl; int flPos = 0; double flPh = 0, trPh = 0;

    double sr = 48000;
    Filt drvHp, drvLp, cabHp, cabLo, cabPk, cabL1, cabL2, eqLo, eqMd, eqHi;
    std::unique_ptr<dsp::Oversampling<float>> os;
    dsp::Compressor<float> comp;
    dsp::Chorus<float> chorus;
    dsp::Reverb reverb;
    AudioBuffer<float> dl; int dlPos = 0; float dlLp[2] {};
    SmoothedValue<float> dlTimeSm;
    std::array<float, 12> cache {};
    float gateEnv = 0, gateGain = 1; int gateHold = 0;
};

//==============================================================================
// 합성 드럼 + 메트로놈 클릭
class DrumKit
{
public:
    void prepare (double sampleRate) { sr = sampleRate; for (auto& v : voices) v.on = false; }

    void trigger (int inst, float vel, int delay)
    {
        switch (inst)
        {
            case kick:  add (delay, 1, 165, 45, 0.11f, 1.1f * vel, 0.42f, 1, 3000, 0.7f, 0.25f * vel, 0.012f); break;
            case snare: add (delay, 2, 230, 170, 0.05f, 0.5f * vel, 0.12f, 2, 1400, 0.7f, 0.7f * vel, 0.18f); break;
            case clap:  for (int i = 0; i < 3; ++i) add (delay + (int) (i * 0.011 * sr), 0, 0, 0, 0, 0, 0, 3, 1300, 1.2f, 0.8f * vel, i < 2 ? 0.02f : 0.16f); break;
            case chh:   for (auto& v : voices) if (v.on && v.tag == ohh) v.chokeAt = delay; // 열린 하이햇 끊기
                        add (delay, 0, 0, 0, 0, 0, 0, 2, 7500, 1.0f, 0.33f * vel, 0.045f); break;
            case ohh:   add (delay, 0, 0, 0, 0, 0, 0, 2, 7000, 1.0f, 0.28f * vel, 0.32f, ohh); break;
            case tomL:  add (delay, 1, 140, 80, 0.25f, 0.8f * vel, 0.38f); break;
            case tomH:  add (delay, 1, 220, 140, 0.2f, 0.7f * vel, 0.3f); break;
            case crash: add (delay, 0, 0, 0, 0, 0, 0, 2, 4500, 0.5f, 0.32f * vel, 1.5f); break;
            default: break;
        }
    }
    // 부드러운 벨 소리 (기본음 + 배음)
    void bell (float freq, float vel, int delay)
    {
        add (delay, 1, freq, freq, 0.01f, 0.22f * vel, 1.6f);
        add (delay, 1, freq * 2.0f, freq * 2.0f, 0.01f, 0.07f * vel, 0.7f);
        add (delay, 1, freq * 3.01f, freq * 3.01f, 0.01f, 0.03f * vel, 0.35f);
    }
    void click (bool accent, int delay) { add (delay, 1, accent ? 1760.0f : 1100.0f, accent ? 1760.0f : 1100.0f, 0.01f, accent ? 0.5f : 0.3f, 0.035f); }

    void render (float* out, int n)
    {
        for (auto& v : voices)
        {
            if (! v.on) continue;
            for (int i = 0; i < n; ++i)
            {
                if (v.delay > 0) { --v.delay; if (v.chokeAt >= 0) --v.chokeAt; continue; }
                if (v.chokeAt == 0) { v.on = false; break; }
                if (v.chokeAt > 0) --v.chokeAt;
                const float t = (float) v.t;
                float s = 0;
                if (v.toneType != 0)
                {
                    const float f = t < v.fdec ? v.f0 * std::pow (v.f1 / v.f0, t / v.fdec) : v.f1;
                    v.ph += f / sr; if (v.ph >= 1) v.ph -= 1;
                    const float w = v.toneType == 1 ? std::sin (MathConstants<float>::twoPi * (float) v.ph)
                                                    : 4.0f * std::abs ((float) v.ph - 0.5f) - 1.0f;
                    s += w * v.peakT * std::exp (-t * 6.9f / v.decT);
                }
                if (v.noiseType != 0)
                    s += v.filt.processSingleSampleRaw (rng.nextFloat() * 2 - 1) * v.peakN * std::exp (-t * 6.9f / v.decN);
                out[i] += s;
                v.t += 1.0 / sr;
                if (t > v.len) { v.on = false; break; }
            }
        }
    }

private:
    struct Voice
    {
        bool on = false; int delay = 0, chokeAt = -1, tag = -1;
        int toneType = 0; float f0 = 0, f1 = 0, fdec = 1, peakT = 0, decT = 1;
        int noiseType = 0; float peakN = 0, decN = 1;
        double t = 0, ph = 0; float len = 0;
        IIRFilter filt;
    };

    void add (int delay, int toneType, float f0, float f1, float fdec, float peakT, float decT,
              int noiseType = 0, float nf = 1000, float nq = 1, float peakN = 0, float decN = 1, int tag = -1)
    {
        Voice* v = nullptr;
        for (auto& x : voices) if (! x.on) { v = &x; break; }
        if (v == nullptr) { v = &voices[(size_t) next]; next = (next + 1) % (int) voices.size(); }
        v->on = true; v->delay = delay; v->chokeAt = -1; v->tag = tag; v->t = 0; v->ph = 0;
        v->toneType = toneType; v->f0 = f0; v->f1 = f1; v->fdec = jmax (0.001f, fdec); v->peakT = peakT; v->decT = jmax (0.001f, decT);
        v->noiseType = noiseType; v->peakN = peakN; v->decN = jmax (0.001f, decN);
        v->len = jmax (toneType ? decT : 0.0f, noiseType ? decN : 0.0f) + 0.05f;
        if (noiseType)
        {
            const float f = (float) jmin ((double) nf, sr * 0.45);
            v->filt.setCoefficients (noiseType == 1 ? IIRCoefficients::makeLowPass (sr, f, nq)
                                   : noiseType == 2 ? IIRCoefficients::makeHighPass (sr, f, nq)
                                                    : IIRCoefficients::makeBandPass (sr, f, nq));
            v->filt.reset();
        }
    }

    double sr = 48000;
    std::array<Voice, 48> voices;
    int next = 0;
    Random rng;
};

//==============================================================================
// 간단한 감산 신스 (오실레이터 2개 + 로우패스 + ADSR)
class Synth
{
public:
    void prepare (double sampleRate) { sr = sampleRate; for (auto& v : voices) v.state = Voice::off; }

    // len < 0 이면 노트오프가 올 때까지 유지 (실시간 MIDI)
    void noteOn (int note, float vel, int delay, int64 lenSamples, const Track& t)
    {
        Voice* v = nullptr;
        for (auto& x : voices) if (x.state == Voice::off) { v = &x; break; }
        if (v == nullptr) { v = &voices[(size_t) next]; next = (next + 1) % (int) voices.size(); }
        const int oct = (int) t.s (synOctave);
        v->note = note; v->freq = 440.0 * std::pow (2.0, (note + oct * 12 - 69) / 12.0);
        v->vel = vel; v->delay = delay; v->remain = lenSamples; v->state = Voice::attack;
        v->env = 0; v->t = 0; v->p1 = 0; v->p2 = 0.37; v->ic1 = v->ic2 = 0;
    }
    void noteOff (int note)
    {
        for (auto& v : voices) if (v.state != Voice::off && v.state != Voice::release && v.note == note && v.remain < 0) v.state = Voice::release;
    }
    void allOff() { for (auto& v : voices) if (v.state != Voice::off) v.state = Voice::release; }

    void render (float* out, int n, const Track& t)
    {
        const int wave = (int) t.s (synWave);
        const float cutoff = t.s (synCutoff), res = t.s (synReso);
        const float atk = 1.0f / (float) (jmax (0.001f, t.s (synAttack)) * sr);
        const float rel = (float) std::exp (-6.9 / (jmax (0.01f, t.s (synRelease)) * sr));
        const float k = 2.0f - 2.0f * res;
        for (auto& v : voices)
        {
            if (v.state == Voice::off) continue;
            float g = 0;
            for (int i = 0; i < n; ++i)
            {
                if (v.delay > 0) { --v.delay; continue; }
                if (v.remain >= 0 && v.state != Voice::release) { if (v.remain == 0) v.state = Voice::release; else --v.remain; }
                if (v.state == Voice::attack) { v.env += atk; if (v.env >= 1) { v.env = 1; v.state = Voice::sustain; } }
                else if (v.state == Voice::release) { v.env *= rel; if (v.env < 0.0005f) { v.state = Voice::off; break; } }
                if ((i & 15) == 0)
                {
                    const double fc = jmin (sr * 0.45, (double) cutoff * (1.0 + 3.0 * std::exp (-v.t / 0.06)));
                    g = (float) std::tan (MathConstants<double>::pi * fc / sr);
                }
                const float dt1 = (float) (v.freq / sr), dt2 = (float) (v.freq * 1.0052 / sr);
                const float x = 0.5f * (osc (wave, v.p1, dt1) + osc (wave, v.p2, dt2));
                v.p1 += dt1; if (v.p1 >= 1) v.p1 -= 1;
                v.p2 += dt2; if (v.p2 >= 1) v.p2 -= 1;
                // TPT state-variable lowpass
                const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
                const float v3 = x - v.ic2, v1 = a1 * v.ic1 + a2 * v3, v2 = v.ic2 + a2 * v.ic1 + a3 * v3;
                v.ic1 = 2 * v1 - v.ic1; v.ic2 = 2 * v2 - v.ic2;
                out[i] += v2 * v.env * v.vel * 0.35f;
                v.t += 1.0 / sr;
            }
        }
    }

private:
    static float blep (float t, float dt)
    {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0;
    }
    static float osc (int wave, double ph, float dt)
    {
        const float p = (float) ph;
        switch (wave)
        {
            case 0: return 2.0f * p - 1.0f - blep (p, dt);                                       // 톱니
            case 1: { float s = p < 0.5f ? 1.0f : -1.0f; s += blep (p, dt); float q = p + 0.5f; if (q >= 1) q -= 1; return s - blep (q, dt); } // 사각
            case 2: return 4.0f * std::abs (p - 0.5f) - 1.0f;                                   // 삼각
            default: return std::sin (MathConstants<float>::twoPi * p);                         // 사인
        }
    }
    struct Voice
    {
        enum State { off, attack, sustain, release } state = off;
        int note = 0, delay = 0; int64 remain = -1; double freq = 110, t = 0, p1 = 0, p2 = 0; float vel = 1, env = 0, ic1 = 0, ic2 = 0;
    };
    double sr = 48000;
    std::array<Voice, 16> voices;
    int next = 0;
};

//==============================================================================
// 곡 재생 엔진 (실시간 재생과 WAV 내보내기에서 같이 사용)
class Renderer
{
public:
    static constexpr int64 noPos = std::numeric_limits<int64>::min();

    explicit Renderer (Project& p, bool withMetronome) : proj (p), metroEnabled (withMetronome) {}

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        for (int i = 0; i < MaxTracks; ++i)
        {
            chains[(size_t) i].prepare (sr, maxBlock);
            synths[(size_t) i].prepare (sr);
            bufs[(size_t) i].setSize (2, maxBlock);
        }
        drums.prepare (sr); metro.prepare (sr);
        metroBuf.setSize (1, maxBlock);
        limiter.prepare ({ sr, (uint32) maxBlock, 2 });
        limiter.setThreshold (-1.0f); limiter.setRelease (100.0f);
    }

    // 아래 상태는 proj.lock 안에서만 바꿈
    std::atomic<bool> playing { false }, reachedEnd { false };
    std::atomic<int64> uiPos { 0 };
    bool recordMode = false;
    int64 pos = 0;
    int nextStep = 0;

    void locate (int64 p)
    {
        pos = p;
        const double sps = proj.samplesPerStep (sr);
        nextStep = p <= 0 ? 0 : (int) std::ceil ((double) p / sps - 1e-9);
        for (auto& s : synths) s.allOff();
        uiPos = p;
    }

    // live: 트랙별 실시간 입력 (모니터링). nullptr 이면 없음
    void process (AudioBuffer<float>& out, int n, const float* const* live, int64* posOut)
    {
        for (int t = 0; t < MaxTracks; ++t) bufs[(size_t) t].clear (0, n);
        metroBuf.clear (0, n);

        const double sps = proj.samplesPerStep (sr);
        const int64 songLen = proj.songLength (sr);
        int done = 0;
        while (done < n)
        {
            if (! playing)
            {
                for (int i = done; i < n; ++i) posOut[i] = noPos;
                break;
            }
            int len = n - done;
            if (pos < songLen) len = (int) jmin ((int64) len, songLen - pos);
            else len = 0;
            if (len > 0)
            {
                segment (done, len, sps);
                for (int i = 0; i < len; ++i) posOut[done + i] = pos + i;
                pos += len; done += len;
            }
            if (pos >= songLen)
            {
                if (proj.loop && ! recordMode) locate (0);
                else { playing = false; reachedEnd = true; }
            }
        }
        uiPos = pos;

        // 실시간 입력 (녹음 대기 트랙 모니터링)
        if (live != nullptr)
            for (int t = 0; t < MaxTracks; ++t)
                if (live[t] != nullptr)
                {
                    bufs[(size_t) t].addFrom (0, 0, live[t], n);
                    bufs[(size_t) t].addFrom (1, 0, live[t], n);
                }

        // 악기 (드럼 머신은 첫 드럼 트랙 하나에만)
        bool drumDone = false;
        for (int t = 0; t < MaxTracks; ++t)
        {
            auto& tr = proj.tracks[(size_t) t];
            if (! tr.active) continue;
            if (tr.type == TrackType::drum && ! drumDone && (drumDone = true)) drums.render (bufs[(size_t) t].getWritePointer (0), n);
            else if (tr.type == TrackType::inst) synths[(size_t) t].render (bufs[(size_t) t].getWritePointer (0), n, tr);
            if (tr.type != TrackType::audio) bufs[(size_t) t].copyFrom (1, 0, bufs[(size_t) t], 0, 0, n);
        }

        // 이펙터 + 믹스
        out.clear (0, n);
        bool anySolo = false;
        for (auto& tr : proj.tracks) if (tr.active && tr.solo) anySolo = true;
        for (int t = 0; t < MaxTracks; ++t)
        {
            auto& tr = proj.tracks[(size_t) t];
            if (! tr.active) continue;
            auto& b = bufs[(size_t) t];
            chains[(size_t) t].process (b, n, tr.fx);
            const bool audible = anySolo ? (tr.solo && ! tr.mute) : ! tr.mute;
            if (! audible) continue;
            const float v = tr.vol * tr.vol;
            const float th = (tr.pan + 1.0f) * MathConstants<float>::pi * 0.25f;
            out.addFrom (0, 0, b, 0, 0, n, v * std::cos (th) * MathConstants<float>::sqrt2);
            out.addFrom (1, 0, b, 1, 0, n, v * std::sin (th) * MathConstants<float>::sqrt2);
        }
        out.applyGain (0, n, proj.master);
        auto blk = dsp::AudioBlock<float> (out).getSubBlock (0, (size_t) n);
        limiter.process (dsp::ProcessContextReplacing<float> (blk));
        out.applyGain (0, n, Decibels::decibelsToGain (-1.0f));   // 리미터가 0 dBFS 로 맞추므로 1 dB 여유

        if (metroEnabled)
        {
            metro.render (metroBuf.getWritePointer (0), n);
            out.addFrom (0, 0, metroBuf, 0, 0, n);
            out.addFrom (1, 0, metroBuf, 0, 0, n);
        }
    }

    // 실시간 MIDI 연주
    void liveNoteOn (int track, int note, float vel, int delay) { if (isPositiveAndBelow (track, MaxTracks)) synths[(size_t) track].noteOn (note, vel, delay, -1, proj.tracks[(size_t) track]); }
    void liveNoteOff (int track, int note) { if (isPositiveAndBelow (track, MaxTracks)) synths[(size_t) track].noteOff (note); }
    void previewDrum (int inst, float vel) { drums.trigger (inst, vel, 0); }
    // 오디오 설정의 테스트 소리: Cmaj9 아르페지오 차임
    void chime()
    {
        const float notes[] = { 523.25f, 659.25f, 783.99f, 987.77f, 1174.66f };
        for (int i = 0; i < 5; ++i) metro.bell (notes[i], 1.0f - (float) i * 0.08f, (int) (i * 0.11 * sr));
    }
    void allNotesOff() { for (auto& s : synths) s.allOff(); }

private:
    void segment (int off, int len, double sps)
    {
        const int64 a = pos, b = pos + len;
        const int totalSteps = proj.bars * proj.stepsPerBar();

        // 메트로놈 (카운트인 구간은 항상)
        if (metroEnabled)
        {
            const double beat = sps * proj.stepsPerBeat();
            const int beatsPerBar = proj.sigNum;
            for (int64 k = (int64) std::ceil ((double) a / beat - 1e-9);; ++k)
            {
                const int64 s = (int64) std::llround ((double) k * beat);
                if (s >= b) break;
                if (s < a) continue;
                if (s < 0 || proj.metro) metro.click (((k % beatsPerBar) + beatsPerBar) % beatsPerBar == 0, off + (int) (s - a));
            }
        }

        // 스텝 시퀀서 (드럼, 악기 노트)
        const float sw = proj.swing;
        while (nextStep < totalSteps)
        {
            const double st = nextStep * sps + ((nextStep & 1) ? sw * sps * 0.66 : 0.0);
            const int64 s = (int64) std::llround (st);
            if (s >= b) break;
            if (s >= a) triggerStep (nextStep, off + (int) (s - a), sps);
            ++nextStep;
        }

        // 오디오 클립
        for (int t = 0; t < MaxTracks; ++t)
        {
            auto& tr = proj.tracks[(size_t) t];
            if (! tr.active || tr.type != TrackType::audio) continue;
            for (auto& c : *tr.clips)
            {
                const int64 cs = c.start, ce = cs + c.buf->getNumSamples();
                const int64 s0 = jmax (a, cs), s1 = jmin (b, ce);
                if (s0 >= s1) continue;
                const float* src = c.buf->getReadPointer (0) + (s0 - cs);
                bufs[(size_t) t].addFrom (0, off + (int) (s0 - a), src, (int) (s1 - s0));
                bufs[(size_t) t].addFrom (1, off + (int) (s0 - a), src, (int) (s1 - s0));
            }
        }
    }

    void triggerStep (int step, int delay, double sps)
    {
        const int spb = proj.stepsPerBar(), bar = step / spb, s = step % spb;
        bool drumDone = false;
        for (int t = 0; t < MaxTracks; ++t)
        {
            auto& tr = proj.tracks[(size_t) t];
            if (! tr.active) continue;
            if (tr.type == TrackType::drum)
            {
                if (drumDone) continue;
                drumDone = true;
                const int pid = proj.arr[bar];
                if (isPositiveAndBelow (pid, NumPat))
                    for (int i = 0; i < NumInst; ++i)
                        if (const float v = proj.pat[pid][i][s]; v > 0) drums.trigger (i, v, delay);
            }
            else if (tr.type == TrackType::inst)
                for (auto& no : *tr.notes)
                    if (no.step == step)
                        synths[(size_t) t].noteOn (no.pitch, no.vel, delay, (int64) (no.len * sps * 0.95), tr);
        }
    }

    Project& proj;
    bool metroEnabled;
    double sr = 48000;
    std::array<FxChain, MaxTracks> chains;
    std::array<Synth, MaxTracks> synths;
    std::array<AudioBuffer<float>, MaxTracks> bufs;
    DrumKit drums, metro;
    AudioBuffer<float> metroBuf;
    dsp::Limiter<float> limiter;
};
