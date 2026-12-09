#pragma once
// AuraPad sound engine: tempo-synced granular pad -> shimmer reverb -> echo -> pulse.
// Plain C++ (no JUCE), nothing is allocated while audio is running.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace aura
{
constexpr float kPi = 3.14159265358979f;

struct Params
{
    float atmos = 0.5f, pad = 0.7f, size = 0.55f, shimmer = 0.3f, tone = 0.55f;
    float motion = 0.4f, texture = 0.15f, echo = 0.2f, pulse = 0.25f;
    float angel = 0.0f, bubbles = 0.0f;
    float width = 1.0f, mix = 0.5f, outputDb = 0.0f;
    int mode = 0, rate = 2, gateStyle = 0;
    bool freeze = false, gateEnabled = false;
};

inline uint8_t gatePatternState (int64_t absoluteStep, int style)
{
    // 0 = rest, 1 = continue the current note, 2 = trigger a new MIDI note.
    static constexpr uint8_t patterns[5][16] = {
        { 2, 1, 0, 0, 2, 1, 0, 0, 2, 1, 2, 1, 2, 1, 2, 1 },
        { 2, 1, 2, 1, 0, 0, 2, 1, 0, 0, 2, 1, 0, 0, 2, 1 },
        { 2, 1, 0, 0, 2, 2, 2, 0, 2, 1, 0, 0, 2, 0, 2, 2 },
        { 2, 1, 2, 2, 2, 1, 2, 2, 2, 1, 0, 0, 2, 1, 2, 1 },
        { 2, 2, 0, 2, 1, 2, 2, 2, 2, 1, 0, 0, 2, 1, 2, 2 }
    };

    const int step = static_cast<int> ((absoluteStep % 16 + 16) % 16);
    return patterns[std::clamp (style, 0, 4)][step];
}

// Character of each atmosphere
struct Mode
{
    float lowGain, highGain;
};

inline const Mode& getMode (int i)
{
    static const Mode m[6] = {
        // low shelf / high shelf linear gains: Heaven, Warm, Ocean, Space, Dark, Lo-Fi
        { 1.00f, 1.55f },
        { 1.45f, 0.62f },
        { 0.88f, 1.25f },
        { 0.90f, 1.72f },
        { 1.38f, 0.42f },
        { 1.20f, 0.30f }
    };
    return m[std::clamp (i, 0, 5)];
}

struct Rng
{
    uint32_t s = 0x12345678u;
    float next()    { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 16777216.0f); }
    float bipolar() { return next() * 2.0f - 1.0f; }
};

struct OnePole
{
    float z = 0, a = 1;
    void setCutoff (float hz, float sr) { a = 1.0f - std::exp (-2.0f * kPi * std::min (hz, sr * 0.45f) / sr); }
    float lp (float x) { z += a * (x - z); return z; }
    float hp (float x) { return x - lp (x); }
    void reset() { z = 0; }
};

struct Delay
{
    std::vector<float> buf;
    int w = 0, mask = 0;
    void prepare (int minSize)
    {
        int n = 1;
        while (n < minSize + 4) n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        mask = n - 1;
        w = 0;
    }
    void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }
    float read (float d) const // d = samples behind the write head, >= 1
    {
        const float pos = (float) w - d + (float) (mask + 1);
        const int i = (int) pos;
        const float f = pos - (float) i;
        const float a = buf[(size_t) (i & mask)], b = buf[(size_t) ((i + 1) & mask)];
        return a + (b - a) * f;
    }
};

struct Allpass
{
    Delay d;
    float len = 100;
    float process (float x)
    {
        const float z = d.read (len);
        const float y = z - 0.62f * x;
        d.push (x + 0.62f * y);
        return y;
    }
};

struct PitchDetector
{
    static constexpr int windowSize = 4096;
    static constexpr int hopSize = 2048;
    static constexpr int firstMidiNote = 40;
    static constexpr int noteCount = 48;
    static constexpr int maxChordNotes = 6;

    void prepare (float sampleRate)
    {
        for (int i = 0; i < windowSize; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * kPi * (float) i / (float) (windowSize - 1));

        for (int i = 0; i < noteCount; ++i)
        {
            const float midi = (float) (firstMidiNote + i);
            const float hz = 440.0f * std::pow (2.0f, (midi - 69.0f) / 12.0f);
            coefficients[(size_t) i] = 2.0f * std::cos (2.0f * kPi * hz / sampleRate);
        }

        reset();
    }

    void reset()
    {
        samples.fill (0.0f);
        detectedNotes.fill (0);
        detectedStrengths.fill (0.0f);
        writePosition = 0;
        samplesWritten = 0;
        samplesSinceAnalysis = 0;
        detectedCount = 0;
        hasRecentChord = false;
        pendingRoot = -1;
        pendingMinor = false;
        pendingChordCount = 0;
        pendingSingleNote = -1;
        pendingSingleCount = 0;
        invalidChordAnalyses = 0;
        recentChordNotes.fill (0);
    }

    void push (float sample)
    {
        samples[(size_t) writePosition] = sample;
        writePosition = (writePosition + 1) & (windowSize - 1);
        samplesWritten = std::min (samplesWritten + 1, windowSize);

        if (++samplesSinceAnalysis >= hopSize)
        {
            samplesSinceAnalysis = 0;
            if (samplesWritten == windowSize)
                analyse();
        }
    }

    std::array<int, maxChordNotes> detectedNotes {};
    std::array<float, maxChordNotes> detectedStrengths {};
    int detectedCount = 0;

    bool getBubbleNotes (std::array<int, 3>& result) const
    {
        if (! hasRecentChord)
            return false;

        result = recentChordNotes;
        return true;
    }

private:
    void analyse()
    {
        float squareSum = 0.0f;
        for (int i = 0; i < windowSize; ++i)
        {
            const float sample = samples[(size_t) ((writePosition + i) & (windowSize - 1))];
            squareSum += sample * sample;
        }

        if (std::sqrt (squareSum / (float) windowSize) < 0.0004f)
        {
            detectedCount = 0;
            pendingChordCount = 0;
            pendingSingleCount = 0;
            if (invalidChordAnalyses < 8)
                ++invalidChordAnalyses;
            if (invalidChordAnalyses >= 8)
                hasRecentChord = false;
            return;
        }

        std::array<float, noteCount> powers {};
        for (int note = 0; note < noteCount; ++note)
        {
            float s1 = 0.0f, s2 = 0.0f;
            const float coefficient = coefficients[(size_t) note];
            for (int i = 0; i < windowSize; ++i)
            {
                const float sample = samples[(size_t) ((writePosition + i) & (windowSize - 1))]
                                     * window[(size_t) i];
                const float s0 = sample + coefficient * s1 - s2;
                s2 = s1;
                s1 = s0;
            }
            powers[(size_t) note] = std::max (0.0f, s1 * s1 + s2 * s2 - coefficient * s1 * s2);
        }

        detectedCount = 0;
        std::array<bool, noteCount> selected {};
        const float strongest = *std::max_element (powers.begin(), powers.end());
        for (int slot = 0; slot < maxChordNotes; ++slot)
        {
            int best = -1;
            float bestPower = strongest * 0.12f;
            for (int note = 0; note < noteCount; ++note)
            {
                if (! selected[(size_t) note] && powers[(size_t) note] > bestPower)
                {
                    best = note;
                    bestPower = powers[(size_t) note];
                }
            }

            if (best < 0)
                break;

            detectedNotes[(size_t) detectedCount] = firstMidiNote + best;
            detectedStrengths[(size_t) detectedCount] = bestPower / strongest;
            ++detectedCount;

            const int pitchClass = best % 12;
            for (int note = 0; note < noteCount; ++note)
                if (note % 12 == pitchClass)
                    selected[(size_t) note] = true;
        }

        updateChordQuality();
    }

    void updateChordQuality()
    {
        int candidateRoot = -1;
        bool candidateMinor = false;
        if (detectedCount < 3)
        {
            pendingChordCount = 0;
            if (invalidChordAnalyses < 8)
                ++invalidChordAnalyses;
            if (invalidChordAnalyses >= 8)
                hasRecentChord = false;
            updateSingleNoteFallback();
            return;
        }

        std::array<float, 12> pitchStrength {};
        for (int i = 0; i < detectedCount; ++i)
        {
            const int pitchClass = detectedNotes[(size_t) i] % 12;
            pitchStrength[(size_t) pitchClass] = std::max (pitchStrength[(size_t) pitchClass],
                                                            detectedStrengths[(size_t) i]);
        }

        const float threshold = *std::max_element (pitchStrength.begin(), pitchStrength.end()) * 0.18f;
        float bestScore = 0.0f;
        for (int root = 0; root < 12; ++root)
            for (int quality = 0; quality < 2; ++quality)
            {
                const int third = quality == 0 ? 4 : 3;
                const float rootStrength = pitchStrength[(size_t) root];
                const float thirdStrength = pitchStrength[(size_t) ((root + third) % 12)];
                const float fifthStrength = pitchStrength[(size_t) ((root + 7) % 12)];
                if (rootStrength < threshold || thirdStrength < threshold || fifthStrength < threshold)
                    continue;

                const float score = rootStrength + thirdStrength + fifthStrength;
                if (score > bestScore)
                {
                    bestScore = score;
                    candidateRoot = root;
                    candidateMinor = quality == 1;
                }
            }

        if (candidateRoot < 0)
        {
            pendingChordCount = 0;
            if (invalidChordAnalyses < 8)
                ++invalidChordAnalyses;
            if (invalidChordAnalyses >= 8)
                hasRecentChord = false;
            updateSingleNoteFallback();
            return;
        }

        invalidChordAnalyses = 0;
        if (candidateRoot == pendingRoot && candidateMinor == pendingMinor)
            pendingChordCount = std::min (pendingChordCount + 1, 2);
        else
        {
            pendingRoot = candidateRoot;
            pendingMinor = candidateMinor;
            pendingChordCount = 1;
        }

        if (pendingChordCount < 2)
        {
            updateSingleNoteFallback();
            return;
        }

        pendingSingleCount = 0;
        const int intervals[3] = { 0, candidateMinor ? 3 : 4, 7 };
        std::array<int, 3> chordNotes {};
        for (int i = 0; i < 3; ++i)
        {
            const int targetClass = (candidateRoot + intervals[i]) % 12;
            int bestNote = -1;
            float bestStrength = 0.0f;
            for (int note = 0; note < detectedCount; ++note)
                if (detectedNotes[(size_t) note] % 12 == targetClass
                    && detectedStrengths[(size_t) note] > bestStrength)
                {
                    bestNote = detectedNotes[(size_t) note];
                    bestStrength = detectedStrengths[(size_t) note];
                }

            if (bestNote < 0)
                return;
            chordNotes[(size_t) i] = bestNote;
        }

        std::sort (chordNotes.begin(), chordNotes.end());
        recentChordNotes = chordNotes;
        hasRecentChord = true;
    }

    void updateSingleNoteFallback()
    {
        if (detectedCount == 0)
        {
            pendingSingleCount = 0;
            return;
        }

        const int note = detectedNotes[0];
        if (note == pendingSingleNote)
            pendingSingleCount = std::min (pendingSingleCount + 1, 2);
        else
        {
            pendingSingleNote = note;
            pendingSingleCount = 1;
        }

        if (pendingSingleCount >= 2 && (! hasRecentChord || invalidChordAnalyses >= 3))
        {
            recentChordNotes = { note, note, note };
            hasRecentChord = true;
        }
    }

    std::array<float, windowSize> samples {};
    std::array<float, windowSize> window {};
    std::array<float, noteCount> coefficients {};
    std::array<int, 3> recentChordNotes {};
    int writePosition = 0, samplesWritten = 0, samplesSinceAnalysis = 0;
    int pendingRoot = -1, pendingChordCount = 0, pendingSingleNote = -1;
    int pendingSingleCount = 0, invalidChordAnalyses = 0;
    bool hasRecentChord = false, pendingMinor = false;
};

class Engine
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        pitchDetector.prepare (sr);
        for (auto& c : capture) c.prepare ((int) (sr * 10.0f));
        for (auto& l : lines) l.prepare ((int) (sr * 0.25f));
        for (auto& e : echoLine) e.prepare ((int) (sr * 4.0f));
        for (auto& e : bubbleRoom) e.prepare ((int) (sr * 0.3f));
        shiftLine.prepare ((int) (sr * 0.2f));
        angelShiftLine.prepare ((int) (sr * 0.2f));

        const float apMs[2][4] = { { 4.7f, 3.6f, 12.7f, 9.3f }, { 5.3f, 3.1f, 11.9f, 10.1f } };
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 4; ++i)
            {
                diff[c][i].len = apMs[c][i] * 0.001f * sr;
                diff[c][i].d.prepare ((int) diff[c][i].len + 8);
            }
        reset();
    }

    void reset()
    {
        for (auto& c : capture) std::fill (c.buf.begin(), c.buf.end(), 0.0f);
        for (auto& l : lines) std::fill (l.buf.begin(), l.buf.end(), 0.0f);
        for (auto& e : echoLine) std::fill (e.buf.begin(), e.buf.end(), 0.0f);
        for (auto& e : bubbleRoom) std::fill (e.buf.begin(), e.buf.end(), 0.0f);
        std::fill (shiftLine.buf.begin(), shiftLine.buf.end(), 0.0f);
        std::fill (angelShiftLine.buf.begin(), angelShiftLine.buf.end(), 0.0f);
        for (auto& c : diff) for (auto& a : c) std::fill (a.d.buf.begin(), a.d.buf.end(), 0.0f);
        for (auto& g : grains) g.active = false;
        for (auto& f : dampLp) f.reset();
        for (auto& f : dampHp) f.reset();
        for (auto* f : { &inHp[0], &inHp[1], &toneA[0], &toneA[1], &toneB[0], &toneB[1],
                         &eqLow[0], &eqLow[1], &eqHigh[0], &eqHigh[1],
                         &echoLp[0], &echoLp[1], &dcOut[0], &dcOut[1], &shiftLp, &angelShiftLp }) f->reset();
        for (auto& f : bubbleDamp) f.reset();
        pitchDetector.reset();
        smoothed = false;
        grainTimer = 0; arpeggioIndex = 0; bubbleRateIndex = -1;
        textureArpeggioActive = false; bubbleShellActive = false;
        nextTextureBeat = 0.0; nextBubbleBeat = 0.0;
        bubbleShellAge = 0; bubbleShellDuration = 1;
        writeGain = 1; pulseGain = 1; gateGain = 1; gateRetriggerSamples = 0;
        shiftPhase = 0; angelShiftPhase = 0; reverbFb = 0; lastGateStep = -1;
        internalBeat = 0; motionPhase = 0;
        for (auto& voice : textureVoices)
            voice.active = false;
    }

    // ppq < 0 means the host transport is stopped: run on our own clock
    void process (float* left, float* right, int num, const Params& p, double bpm, double ppq)
    {
        const Mode& m = getMode (p.mode);
        bpm = std::clamp (bpm, 30.0, 300.0);
        const float beat = (float) (60.0 / bpm) * sr;
        const double beatInc = bpm / (60.0 * sr);
        const float gateSmooth = 1.0f - std::exp (-1.0f / (0.002f * sr));
        if (ppq >= 0) internalBeat = ppq;

        // The ATMOS macro moves several things together
        const float at = p.atmos;
        const float shim = std::clamp (p.shimmer + (at - 0.5f) * 0.5f, 0.0f, 1.0f);

        Smooth target;
        target.pad     = std::clamp (p.pad + (at - 0.5f) * 0.4f, 0.0f, 1.0f);
        const float angel = std::clamp (p.angel, 0.0f, 1.0f);
        target.t60     = std::clamp ((1.0f + p.size * p.size * 22.0f) * (0.4f + 1.2f * at)
                                      * (1.0f + 0.75f * angel), 0.5f, 40.0f);
        target.scale   = 0.7f + p.size * 0.8f + at * 0.3f;
        target.shimmer = std::clamp (shim + angel * 0.65f, 0.0f, 1.0f);
        target.cutoff  = std::clamp (350.0f * std::pow (45.0f, p.tone)
                                      * std::pow (2.0f, (at - 0.5f) * 1.6f + angel * 1.2f), 150.0f, 19000.0f);
        target.motion  = p.motion;
        target.lowGain = m.lowGain;
        target.highGain = m.highGain;
        target.angle   = 0.0f;
        target.texture = p.texture;
        target.echo    = p.echo;
        target.pulse   = p.pulse;
        target.width   = p.width * (0.8f + 0.4f * at) * (1.0f + 0.15f * angel);
        target.angel   = angel;
        target.dry     = std::cos (p.mix * kPi * 0.5f);
        target.wet     = std::sin (p.mix * kPi * 0.5f);
        target.out     = std::pow (10.0f, p.outputDb / 20.0f);
        if (! smoothed) { s = target; smoothed = true; }

        const float rates[5] = { 4.0f, 2.0f, 1.0f, 0.5f, 0.25f };
        const float rateBeats = rates[std::clamp (p.rate, 0, 4)];
        const float smooth = 1.0f - std::exp (-1.0f / (0.05f * sr));
        const float echoTime = std::min (beat * 0.75f, sr * 3.9f); // dotted eighth

        for (int c = 0; c < 2; ++c)
        {
            inHp[c].setCutoff (70.0f, sr);
            echoLp[c].setCutoff (3200.0f, sr);
            dcOut[c].setCutoff (25.0f, sr);
        }
        for (int i = 0; i < 8; ++i)
        {
            dampLp[i].setCutoff (10000.0f, sr);
            dampHp[i].setCutoff (90.0f, sr);
        }
        shiftLp.setCutoff (6000.0f, sr);
        for (auto& f : bubbleDamp)
            f.setCutoff (5500.0f, sr);
        for (int c = 0; c < 2; ++c)
        {
            eqLow[c].setCutoff (220.0f, sr);
            eqHigh[c].setCutoff (3200.0f, sr);
        }

        for (int n = 0; n < num; ++n)
        {
            approach (target, smooth);
            const double beats = internalBeat;
            internalBeat += beatInc;

            if ((n & 31) == 0) updateSlow();

            const float dryL = left[n], dryR = right[n];
            if (p.bubbles > 0.001f || s.texture > 0.001f)
                pitchDetector.push ((dryL + dryR) * 0.5f);
            const float inL = inHp[0].hp (dryL), inR = inHp[1].hp (dryR);

            // Capture (freeze stops writing, with a short fade to avoid clicks)
            writeGain += ((p.freeze ? 0.0f : 1.0f) - writeGain) * 0.002f;
            if (writeGain > 0.001f)
            {
                const int w = capture[0].w;
                capture[0].push (inL * writeGain + capture[0].buf[(size_t) w] * (1.0f - writeGain));
                capture[1].push (inR * writeGain + capture[1].buf[(size_t) w] * (1.0f - writeGain));
            }

            // Granular pad
            if (--grainTimer <= 0)
            {
                const float len = std::clamp (beat * std::max (rateBeats, 0.5f), sr * 0.25f, sr * 1.4f);
                spawn (len, beat);
                grainTimer = (int) (len / 6.0f);
            }

            float gl = 0, gr = 0;
            for (auto& g : grains)
            {
                if (! g.active) continue;
                const float win = 0.5f - 0.5f * std::cos (2.0f * kPi * g.age / g.len);
                const float d = std::max (2.0f, g.delay);
                gl += capture[0].read (d) * win * g.gainL;
                gr += capture[1].read (d) * win * g.gainR;
                g.delay += writeGain - g.ratio;
                if (++g.age >= g.len) g.active = false;
            }
            gl *= 0.55f; gr *= 0.55f;

            float textureL = 0.0f, textureR = 0.0f;
            if (s.texture > 0.001f)
            {
                if (! textureArpeggioActive)
                {
                    nextTextureBeat = std::ceil (beats * 2.0 - 1.0e-9) * 0.5;
                    arpeggioIndex = 0;
                    textureArpeggioActive = true;
                }

                if (beats + 1.0e-9 >= nextTextureBeat)
                {
                    std::array<int, 3> notes {};
                    static constexpr int arpeggioPattern[4] = { 0, 1, 2, 1 };
                    if (pitchDetector.getBubbleNotes (notes)
                        && spawnArpeggioVoice (notes[(size_t) arpeggioPattern[arpeggioIndex % 4]],
                                               (float) (60.0 / bpm)))
                    {
                        ++arpeggioIndex;
                    }
                    nextTextureBeat += 0.5;
                }
            }
            else
                textureArpeggioActive = false;

            for (auto& voice : textureVoices)
            {
                if (! voice.active)
                    continue;

                const float time = (float) voice.age / sr;
                const float attack = 1.0f - std::exp (-time / 0.004f);
                const float decay = std::exp (-time / voice.decaySeconds);
                const float releaseProgress = std::clamp (
                    (float) (voice.duration - voice.age) / (0.02f * sr), 0.0f, 1.0f);
                const float release = 0.5f - 0.5f * std::cos (kPi * releaseProgress);
                const float fundamental = std::sin (voice.phase);
                float note = fundamental;
                if (voice.frequency * 2.0f < sr * 0.45f)
                    note += 0.32f * std::sin (voice.phase * 2.003f);
                if (voice.frequency * 3.0f < sr * 0.45f)
                    note += 0.12f * std::sin (voice.phase * 3.011f);
                if (voice.frequency * 4.0f < sr * 0.45f)
                    note += 0.045f * std::sin (voice.phase * 4.025f);

                const float sample = note * attack * decay * release * voice.gain * s.texture;
                const float pan = voice.pan;
                textureL += sample * std::cos (pan * kPi * 0.5f);
                textureR += sample * std::sin (pan * kPi * 0.5f);
                voice.phase += 2.0f * kPi * voice.frequency / sr;
                if (voice.phase >= 2.0f * kPi)
                    voice.phase -= 2.0f * kPi;
                if (++voice.age >= voice.duration)
                    voice.active = false;
            }

            const float srcL = inL + (gl - inL) * s.pad + textureL;
            const float srcR = inR + (gr - inR) * s.pad + textureR;

            // Reverb: diffusion + 8 line feedback delay network
            float dl = srcL, dr = srcR;
            for (int i = 0; i < 4; ++i) { dl = diff[0][i].process (dl); dr = diff[1][i].process (dr); }

            const float shifted = pitchShift (shiftLine, shiftPhase, shiftLp, reverbFb);
            const float angelShifted = s.angel > 0.001f
                ? pitchShift (angelShiftLine, angelShiftPhase, angelShiftLp, (srcL + srcR) * 0.5f)
                : 0.0f;

            std::array<float, 8> v;
            for (int i = 0; i < 8; ++i)
            {
                const float d = baseMs[i] * 0.001f * sr * s.scale;
                v[(size_t) i] = dampHp[i].hp (dampLp[i].lp (lines[(size_t) i].read (d)));
            }

            const float rl = (v[0] - v[2] + v[4] - v[6]) * 0.5f;
            const float rr = (v[1] - v[3] + v[5] - v[7]) * 0.5f;
            reverbFb = (rl + rr) * 0.5f;

            for (int i = 0; i < 8; ++i) v[(size_t) i] *= lineGain[i];
            for (int h = 1; h < 8; h <<= 1) // Hadamard
                for (int i = 0; i < 8; i += h * 2)
                    for (int j = i; j < i + h; ++j)
                    {
                        const float a = v[(size_t) j], b = v[(size_t) (j + h)];
                        v[(size_t) j] = a + b;
                        v[(size_t) (j + h)] = a - b;
                    }
            const float inject = inputNorm;
            const float sh = std::tanh (shifted) * s.shimmer * 0.45f;
            for (int i = 0; i < 8; ++i)
                lines[(size_t) i].push (v[(size_t) i] * 0.35355339f + ((i & 1) ? dr : dl) * inject + sh * inject);

            // Pad + reverb
            float wl = srcL * 0.45f + rl * 0.9f;
            float wr = srcR * 0.45f + rr * 0.9f;

            // Tone filter (two poles) with slow movement
            wl = toneB[0].lp (toneA[0].lp (wl));
            wr = toneB[1].lp (toneA[1].lp (wr));
            const float angelLayer = std::tanh (angelShifted) * s.angel * 0.45f;
            wl += angelLayer;
            wr += angelLayer;

            const float lowL = eqLow[0].lp (wl), lowR = eqLow[1].lp (wr);
            const float highL = eqHigh[0].hp (wl), highR = eqHigh[1].hp (wr);
            wl += lowL * (s.lowGain - 1.0f) + highL * (s.highGain - 1.0f);
            wr += lowR * (s.lowGain - 1.0f) + highR * (s.highGain - 1.0f);

            // Ping-pong echo locked to tempo
            echoSmooth += (echoTime - echoSmooth) * 0.0002f;
            const float el = echoLine[0].read (std::max (2.0f, echoSmooth));
            const float er = echoLine[1].read (std::max (2.0f, echoSmooth));
            echoLine[0].push (echoLp[0].lp ((wl + wr) * 0.5f * s.echo + er * 0.55f));
            echoLine[1].push (echoLp[1].lp (el * 0.55f));
            wl += el * 0.7f;
            wr += er * 0.7f;

            static constexpr float bubbleRates[5] = { 0.0f, 0.5f, 1.0f, 2.0f, 3.0f };
            const int bubbleRate = std::clamp ((int) std::lround (p.bubbles * 4.0f), 0, 4);
            const double bubbleInterval = bubbleRate > 0 ? 1.0 / bubbleRates[bubbleRate] : 0.0;
            if (bubbleRate != bubbleRateIndex)
            {
                bubbleRateIndex = bubbleRate;
                bubbleShellActive = false;
                if (bubbleRate > 0)
                {
                    nextBubbleBeat = std::ceil (beats / bubbleInterval - 1.0e-9) * bubbleInterval;
                }
            }

            float growth = 1.0f;
            float shellEnvelope = 0.0f;
            if (bubbleRate > 0)
            {
                if (beats + 1.0e-9 >= nextBubbleBeat)
                {
                    bubbleShellActive = true;
                    bubbleShellAge = 0;
                    bubbleShellDuration = std::max (1, (int) (bubbleInterval / beatInc));
                    nextBubbleBeat += bubbleInterval;
                }

                if (bubbleShellActive)
                {
                    const float progress = (float) bubbleShellAge / (float) bubbleShellDuration;
                    growth = progress * progress * (3.0f - 2.0f * progress);
                    shellEnvelope = std::sin (progress * kPi);
                }
            }

            const float intervalSeconds = bubbleRate > 0
                ? (float) (bubbleInterval * beat / sr)
                : 0.76f;
            const float maxBubbleDelay = std::min (0.19f, intervalSeconds * 0.25f);
            const float minBubbleDelay = std::min (0.018f, maxBubbleDelay * 0.4f);
            const float sphereSize = minBubbleDelay + (maxBubbleDelay - minBubbleDelay) * growth;
            const float delayScale = sphereSize * sr;
            const float room0 = bubbleRoom[0].read (delayScale * 0.73f);
            const float room1 = bubbleRoom[1].read (delayScale * 0.89f);
            const float room2 = bubbleRoom[2].read (delayScale * 1.07f);
            const float room3 = bubbleRoom[3].read (delayScale * 1.31f);
            const float feedback0 = (room0 + room1 + room2 + room3) * 0.5f;
            const float feedback1 = (room0 - room1 + room2 - room3) * 0.5f;
            const float feedback2 = (room0 + room1 - room2 - room3) * 0.5f;
            const float feedback3 = (room0 - room1 - room2 + room3) * 0.5f;
            const float shellSend = shellEnvelope * 0.65f * (0.35f + 0.65f * growth);
            bubbleRoom[0].push (bubbleDamp[0].lp (feedback0 * 0.54f + wl * shellSend));
            bubbleRoom[1].push (bubbleDamp[1].lp (feedback1 * 0.54f + wr * shellSend));
            bubbleRoom[2].push (bubbleDamp[2].lp (feedback2 * 0.54f + wr * shellSend));
            bubbleRoom[3].push (bubbleDamp[3].lp (feedback3 * 0.54f + wl * shellSend));
            const float sphereMid = (room0 + room1 + room2 + room3) * 0.25f;
            const float sphereSide = (room0 - room1 + room2 - room3) * 0.25f * growth;
            wl += (sphereMid + sphereSide) * shellEnvelope * 0.45f;
            wr += (sphereMid - sphereSide) * shellEnvelope * 0.45f;
            if (bubbleShellActive && ++bubbleShellAge >= bubbleShellDuration)
                bubbleShellActive = false;

            // Tempo pulse (soft side-chain style breathing)
            double ph = beats / rateBeats;
            ph -= std::floor (ph);
            const float rise = std::min (1.0f, (float) ph * 1.8f);
            const float shape = 1.0f - s.pulse * (1.0f - rise * rise * (3.0f - 2.0f * rise));
            pulseGain += (shape - pulseGain) * 0.004f;
            wl *= pulseGain;
            wr *= pulseGain;

            // Stereo width
            const float mid = (wl + wr) * 0.5f, side = (wl - wr) * 0.5f * s.width;
            wl = dcOut[0].hp (mid + side);
            wr = dcOut[1].hp (mid - side);

            motionPhase += s.motion * 0.18f / sr;
            if (motionPhase >= 1.0f)
                motionPhase -= 1.0f;
            const float orbit = (s.angle + motionPhase) * 2.0f * kPi;
            const float orbitPan = std::sin (orbit) * std::clamp (s.motion * 2.0f, 0.0f, 1.0f);
            const float wetPosition = 0.5f + 0.5f * orbitPan;
            const float dryPosition = 1.0f - wetPosition;
            const float wetGainL = std::cos (wetPosition * kPi * 0.5f);
            const float wetGainR = std::sin (wetPosition * kPi * 0.5f);
            const float dryGainL = std::cos (dryPosition * kPi * 0.5f);
            const float dryGainR = std::sin (dryPosition * kPi * 0.5f);
            const float dryMono = (dryL + dryR) * 0.5f * s.dry;
            const float wetMonoL = wl * 2.8f * s.wet;
            const float wetMonoR = wr * 2.8f * s.wet;
            const int64_t absoluteGateStep = (int64_t) std::floor (beats * 4.0 + 1.0e-9);
            const uint8_t gateState = p.gateEnabled ? gatePatternState (absoluteGateStep, p.gateStyle) : 1;
            if (absoluteGateStep != lastGateStep)
            {
                lastGateStep = absoluteGateStep;
                if (p.gateEnabled && gateState == 2)
                    gateRetriggerSamples = std::max (1, (int) (sr * 0.004f));
            }
            if (! p.gateEnabled)
                gateRetriggerSamples = 0;
            float gateTarget = gateState == 0 ? 0.0f : 1.0f;
            if (gateRetriggerSamples > 0)
            {
                if (gateState != 0)
                    gateTarget = 0.0f;
                --gateRetriggerSamples;
            }
            gateGain += (gateTarget - gateGain) * gateSmooth;
            left[n] = limit ((dryMono * dryGainL + wetMonoL * wetGainL) * s.out * gateGain);
            right[n] = limit ((dryMono * dryGainR + wetMonoR * wetGainR) * s.out * gateGain);
        }
    }

private:
    struct Smooth
    {
        float pad, t60, scale, shimmer, cutoff, motion, angle, texture, echo, pulse, width, dry, wet, out;
        float lowGain, highGain, angel;
    };

    struct Grain
    {
        bool active = false;
        float delay = 0, ratio = 1, age = 0, len = 1, gainL = 1, gainR = 1;
    };

    struct TextureVoice
    {
        bool active = false;
        float phase = 0.0f, frequency = 0.0f, gain = 0.0f, pan = 0.5f, decaySeconds = 0.6f;
        int age = 0, duration = 1;
    };

    void approach (const Smooth& t, float k)
    {
        auto go = [k] (float& v, float to) { v += (to - v) * k; };
        go (s.pad, t.pad);         go (s.t60, t.t60);     go (s.scale, t.scale);
        go (s.shimmer, t.shimmer); go (s.cutoff, t.cutoff); go (s.motion, t.motion); go (s.angel, t.angel);
        go (s.angle, t.angle);
        go (s.texture, t.texture); go (s.echo, t.echo);   go (s.pulse, t.pulse);
        go (s.width, t.width);     go (s.dry, t.dry);     go (s.wet, t.wet);
        go (s.out, t.out);         go (s.lowGain, t.lowGain); go (s.highGain, t.highGain);
    }

    void updateSlow()
    {
        float energy = 0;
        for (int i = 0; i < 8; ++i)
        {
            const float seconds = baseMs[i] * 0.001f * s.scale;
            lineGain[i] = std::pow (10.0f, -3.0f * seconds / s.t60);
            energy += lineGain[i] * lineGain[i];
        }
        // keep loudness roughly even between short and very long tails
        inputNorm = 0.6f * std::sqrt (std::max (0.02f, 1.0f - energy / 8.0f));

        for (int c = 0; c < 2; ++c)
        {
            toneA[c].setCutoff (s.cutoff, sr);
            toneB[c].setCutoff (s.cutoff, sr);
        }

    }

    void spawn (float len, float beat)
    {
        for (auto& g : grains)
        {
            if (g.active) continue;
            const float r = rng.next();
            const float up = 0.08f * (0.3f + 1.4f * s.shimmer);
            float ratio = 1.0f, gain = 1.0f;
            if (r < up)                               { ratio = 2.0f; gain = 0.55f; }
            else if (r < up + 0.08f)                 { ratio = 0.5f; gain = 0.9f; }
            else if (r < up + 0.14f)                 { ratio = 1.4983f; gain = 0.6f; }
            ratio *= 1.0f + rng.bipolar() * 0.001f;

            const float spread = std::min (beat * 2.0f, sr * 2.5f);
            g.delay = len * std::max (0.0f, ratio - 1.0f) + sr * 0.03f + rng.next() * spread;
            g.ratio = ratio;
            g.age = 0;
            g.len = len;
            const float pan = 0.5f + rng.bipolar() * 0.4f;
            g.gainL = std::cos (pan * kPi * 0.5f) * 1.3f * gain;
            g.gainR = std::sin (pan * kPi * 0.5f) * 1.3f * gain;
            g.active = true;
            return;
        }
    }

    bool spawnArpeggioVoice (int midiNote, float beatSeconds)
    {
        for (auto& voice : textureVoices)
        {
            if (voice.active)
                continue;

            const float midi = (float) midiNote;
            voice.frequency = 440.0f * std::pow (2.0f, (midi - 69.0f) / 12.0f);
            voice.phase = 0.0f;
            voice.gain = 0.16f;
            voice.pan = 0.5f + rng.bipolar() * 0.22f;
            voice.decaySeconds = std::clamp (beatSeconds * 1.25f, 0.25f, 0.9f);
            voice.age = 0;
            voice.duration = std::max (1, (int) (sr * voice.decaySeconds * 4.5f));
            voice.active = true;
            return true;
        }
        return false;
    }

    // Two-head delay line pitch shifter, one octave up
    float pitchShift (Delay& line, float& phase, OnePole& filter, float x)
    {
        line.push (x);
        const float win = sr * 0.09f;
        phase += 1.0f / win;
        if (phase >= 1.0f) phase -= 1.0f;
        float out = 0;
        for (int h = 0; h < 2; ++h)
        {
            float ph = phase + 0.5f * (float) h;
            if (ph >= 1.0f) ph -= 1.0f;
            const float sn = std::sin (kPi * ph);
            out += line.read (2.0f + (1.0f - ph) * win) * sn * sn;
        }
        return filter.lp (out);
    }

    static float limit (float x)
    {
        if (! std::isfinite (x)) return 0.0f;
        const float t = 0.8f, a = std::abs (x);
        if (a <= t) return x;
        return std::copysign (t + (1.0f - t) * std::tanh ((a - t) / (1.0f - t)), x);
    }

    float sr = 44100;
    Smooth s {};
    bool smoothed = false;
    Rng rng;
    PitchDetector pitchDetector;
    Delay capture[2], echoLine[2], bubbleRoom[4], shiftLine, angelShiftLine;
    std::array<Delay, 8> lines;
    Allpass diff[2][4];
    std::array<Grain, 32> grains;
    OnePole inHp[2], toneA[2], toneB[2], eqLow[2], eqHigh[2], echoLp[2], bubbleDamp[4], dcOut[2],
             shiftLp, angelShiftLp, dampLp[8], dampHp[8];
    float lineGain[8] {};
    const float baseMs[8] = { 31.7f, 37.9f, 43.1f, 53.3f, 61.7f, 71.3f, 83.9f, 97.1f };
    int grainTimer = 0, arpeggioIndex = 0, bubbleRateIndex = -1;
    int bubbleShellAge = 0, bubbleShellDuration = 1;
    bool textureArpeggioActive = false, bubbleShellActive = false;
    double nextTextureBeat = 0.0, nextBubbleBeat = 0.0;
    float writeGain = 1, pulseGain = 1, gateGain = 1, shiftPhase = 0, angelShiftPhase = 0, reverbFb = 0;
    float inputNorm = 0.2f, motionPhase = 0, echoSmooth = 22050;
    int gateRetriggerSamples = 0;
    int64_t lastGateStep = -1;
    std::array<TextureVoice, 12> textureVoices;
    double internalBeat = 0;
};
} // namespace aura
