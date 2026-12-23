#include "TailEngine.h"
#include "Presets.h"

using namespace lbfx;

TailEngine::Settings TailEngine::makeSettings (const std::function<float (const char*)>& get, double bpm, double sampleRate)
{
    Settings s;
    const float a = get ("amount");
    const float macro = 0.5f + 0.5f * a;           // INTENSIDAD escala "cuanto efecto", no el volumen

    s.reverse    = get ("reverse") > 0.5f;
    s.tape       = get ("pitchMode") > 0.5f;
    s.pitchStart = get ("pitchStart");
    s.pitchEnd   = get ("pitchEnd");
    s.formant    = get ("formant");
    s.harm1 = get ("harm1"); s.harm1Mix = get ("harm1Mix") * macro;
    s.harm2 = get ("harm2"); s.harm2Mix = get ("harm2Mix") * macro;

    const int ssync = (int) get ("stutSync");
    s.stutMs   = ssync > 0 && bpm > 0 ? (float) (echoSyncBeats (ssync) * 60000.0 / bpm) : get ("stutMs");
    s.stutReps = (int) std::round (get ("stutReps"));

    s.filtType = (int) get ("filtType");
    s.cutStart = get ("cutStart"); s.cutEnd = get ("cutEnd"); s.reso = get ("reso");
    s.drive  = get ("drive") * macro;
    s.comp   = get ("comp") * macro;
    s.crush  = get ("crush") * macro;
    s.ringHz = get ("ringHz");

    const int esync = (int) get ("echoSync");
    s.echoSamples = (float) (esync > 0 && bpm > 0 ? echoSyncBeats (esync) * 60.0 / bpm * sampleRate
                                                   : get ("echoMs") * 0.001 * sampleRate);
    s.echoFb   = juce::jmin (0.92f, get ("echoFb") * (0.55f + 0.45f * a));
    s.echoTone = get ("echoTone");
    s.echoMod  = get ("echoMod");
    s.pingpong = get ("pingpong") > 0.5f;

    s.revMix  = get ("revMix") * (0.45f + 0.55f * a);
    s.revSize = get ("revSize"); s.revDamp = get ("revDamp"); s.revPre = get ("revPre");
    s.freeze  = get ("freeze") > 0.5f;
    s.widthStart = 1.0f + (get ("widthStart") - 1.0f) * macro;
    s.width      = 1.0f + (get ("width") - 1.0f) * macro;
    s.chorus  = get ("chorus") * macro;
    s.tailSec = get ("tailSec");
    s.lowCut  = get ("lowCut");
    s.gain    = get ("mix") * juce::jmin (1.0f, a * 2.5f) * juce::Decibels::decibelsToGain (get ("trim"));
    return s;
}

//==============================================================================
void TailEngine::prepare (double sampleRate, int maximumBlock)
{
    sr = sampleRate;
    maxBlock = juce::jmax (maximumBlock, 512);
    word.setSize (2, (int) (8.0 * sr));      // partes largas de la linea de tiempo
    wet.setSize (2, maxBlock);
    delay.setSize (2, (int) (3.2 * sr));
    chorusBuf.setSize (2, (int) (0.05 * sr));
    filter.prepare ({ sr, (juce::uint32) maxBlock, 2 });
    os = std::make_unique<juce::dsp::Oversampling<float>> (2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
    os->initProcessing ((size_t) maxBlock);
    reverb.prepare (sr);
    gainSm.reset (sr, 0.03);  driveSm.reset (sr, 0.03);  widthSm.reset (sr, 0.05);
    reset();
}

void TailEngine::reset()
{
    word.clear(); delay.clear(); chorusBuf.clear(); filter.reset(); reverb.reset();
    if (os) os->reset();
    for (auto& v : voices) v = {};
    for (auto* f : { &echoToneL, &echoToneR, &hp1L, &hp1R, &hp2L, &hp2R }) f->reset();
    playing = active = releasing = false;
    wordLen = 0; delayWrite = chorusWrite = 0; elapsed = 0; playerEndAt = -1;
    compEnv = 0; duckGain = 1; releaseGain = 1; echoCur = 0;
}

void TailEngine::trigger (const juce::AudioBuffer<float>& ring, int ringSize, juce::int64 start, juce::int64 end, const Settings& s)
{
    const int len = (int) juce::jlimit<juce::int64> (0, word.getNumSamples(), end - start);
    if (len < (int) (0.03 * sr))
        return;

    for (int ch = 0; ch < 2; ++ch)
    {
        auto* dst = word.getWritePointer (ch);
        auto* src = ring.getReadPointer (ch);
        for (int i = 0; i < len; ++i)
            dst[i] = src[(int) ((start + i) % ringSize)];
    }
    wordLen = len;
    period = estimatePeriod (word.getReadPointer (0), len, sr);

    for (int k = 0; k < numPeaks; ++k)
    {
        const int a = k * len / numPeaks, b = juce::jmax (a + 1, (k + 1) * len / numPeaks);
        float pk = 0.0f;
        for (int i = a; i < b && i < len; ++i)
            pk = juce::jmax (pk, std::abs (word.getSample (0, i)), std::abs (word.getSample (1, i)));
        peaks[(size_t) k].store (pk);
    }
    captureCount.fetch_add (1);

    // donde termina de verdad la palabra (sin la cola de silencio que deja el detector):
    // ultimo tramo de 5 ms con energia por encima del 15% del pico
    int effEnd = len;
    {
        const int w = juce::jmax (16, (int) (0.005 * sr));
        float peakRms = 0;
        int nW = 0;                // buffer fijo: sin asignar memoria en el hilo de audio
        for (int i = 0; i + w <= len && nW < (int) rmsScratch.size(); i += w)
        {
            double e = 0;
            for (int k = 0; k < w; ++k) { const float x = word.getSample (0, i + k) + word.getSample (1, i + k); e += x * x; }
            rmsScratch[(size_t) nW] = (float) std::sqrt (e / w);
            peakRms = juce::jmax (peakRms, rmsScratch[(size_t) nW++]);
        }
        for (int k = nW - 1; k >= 0; --k)
            if (rmsScratch[(size_t) k] > 0.15f * peakRms) { effEnd = juce::jmin (len, (k + 1) * w + (int) (0.015 * sr)); break; }
    }

    int reps = 1;
    if (s.stutMs > 0.5f)
    {
        segLen   = juce::jlimit (64, effEnd, (int) (s.stutMs * 0.001 * sr));
        segStart = effEnd - segLen;              // la ultima silaba (con energia real)
        reps     = juce::jmax (1, s.stutReps);
    }
    else { segStart = 0; segLen = len; }

    const bool on[3] = { true, s.harm1Mix > 0.001f, s.harm2Mix > 0.001f };
    for (int h = 0; h < 3; ++h)
    {
        auto& v = voices[(size_t) h];
        v.on = v.spawning = on[h];
        v.reps = reps; v.src = 0.0; v.nextGrain = 0.0;
        for (auto& g : v.grains) g.on = false;
    }
    elapsed = 0; playerEndAt = -1;
    playing = active = true;
    releasing = false; releaseGain = 1.0f;
}

//==============================================================================
// Las 3 voces. Modo Tape = cambio de velocidad (pitch y tiempo juntos, como cinta).
// Modo Vocal = granular sincronizado al periodo de la voz (PSOLA simplificado):
// el pitch cambia sin cambiar la duracion y los formantes se mueven por separado.
void TailEngine::renderVoices (float* L, float* R, int n, const Settings& s)
{
    const double tailSamples = juce::jmax (0.2, (double) s.tailSec) * sr;
    const float* w0 = word.getReadPointer (0, segStart);
    const float* w1 = word.getReadPointer (1, segStart);
    const double fade = juce::jmax (16.0, juce::jmin (segLen * 0.5, 0.004 * sr));
    const float offs[3] = { 0.0f, s.harm1, s.harm2 };
    const float gl[3]   = { 1.0f, s.harm1Mix, s.harm2Mix * 0.75f };
    const float gr[3]   = { 1.0f, s.harm1Mix * 0.75f, s.harm2Mix };
    const bool plainMain = ! s.tape && s.pitchStart == 0.0f && s.pitchEnd == 0.0f && s.formant == 0.0f;
    const double formantRatio = std::exp2 (s.formant / 12.0);
    const double dir = s.reverse ? -1.0 : 1.0;

    auto readAt = [&] (double p, float& l, float& r)
    {
        if (p < 0.0 || p > segLen - 1.001) { l = r = 0.0f; return; }
        const int i0 = (int) p; const float fr = (float) (p - i0);
        l = w0[i0] + fr * (w0[i0 + 1] - w0[i0]);
        r = w1[i0] + fr * (w1[i0 + 1] - w1[i0]);
    };
    auto edge = [&] (double p) { return (float) juce::jlimit (0.0, 1.0, juce::jmin (p / fade, (segLen - 1 - p) / fade)); };

    for (int i = 0; i < n; ++i)
    {
        float outL = 0, outR = 0;
        bool any = false;
        const double tg = juce::jmin (1.0, (elapsed + i) / (tailSamples * 0.6));
        const double semiBase = s.pitchStart + (s.pitchEnd - s.pitchStart) * tg;

        for (int h = 0; h < 3; ++h)
        {
            auto& v = voices[(size_t) h];
            if (! v.on) continue;
            const double pr = std::exp2 ((semiBase + offs[h]) / 12.0);
            float l = 0, r = 0;

            if (s.tape || (h == 0 && plainMain))
            {
                // lectura directa (varispeed)
                const double rate = s.tape ? juce::jmax (0.03, pr) : 1.0;
                const double p = s.reverse ? segLen - 1 - v.src : v.src;
                readAt (p, l, r);
                const float e = edge (v.src);
                l *= e; r *= e;
                v.src += rate;
                if (v.src >= segLen - 1) { if (--v.reps > 0) v.src = 0.0; else v.on = v.spawning = false; }
            }
            else
            {
                // granular / PSOLA
                if (v.spawning)
                {
                    v.nextGrain -= 1.0;
                    if (v.nextGrain <= 0.0)
                    {
                        const bool psola = period > 0.0;
                        const int len = psola ? (int) (2.0 * period) : (int) (0.04 * sr);
                        const double hop = psola ? period / pr : len * 0.5;
                        for (auto& g : v.grains)
                            if (! g.on)
                            {
                                g.on = true; g.t = 0; g.len = juce::jmax (32, len);
                                g.centre = s.reverse ? segLen - 1 - v.src : v.src;
                                g.rate = (psola ? formantRatio : pr) * dir;
                                g.gain = (float) (hop / (0.5 * g.len)) * edge (v.src);
                                break;
                            }
                        v.nextGrain += hop;
                    }
                    v.src += 1.0;
                    if (v.src >= segLen - 1) { if (--v.reps > 0) v.src = 0.0; else v.spawning = false; }
                }
                bool grainsOn = false;
                for (auto& g : v.grains)
                {
                    if (! g.on) continue;
                    float gl0, gr0;
                    readAt (g.centre + (g.t - g.len * 0.5) * g.rate, gl0, gr0);
                    const float wv = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) g.t / (float) g.len);
                    l += gl0 * wv * g.gain; r += gr0 * wv * g.gain;
                    if (++g.t >= g.len) g.on = false; else grainsOn = true;
                }
                if (! v.spawning && ! grainsOn) v.on = false;
            }
            outL += l * gl[h];
            outR += r * gr[h];
            any = any || v.on;
        }
        L[i] = outL; R[i] = outR;
        if (playing && ! any) { playing = false; playerEndAt = elapsed + i; }
    }
}

//==============================================================================
void TailEngine::process (juce::AudioBuffer<float>& io, int numSamples, const Settings& s)
{
    if (! active)
        return;

    // bloques internos de tamano fijo: nunca asigna memoria en el hilo de audio
    if (numSamples > maxBlock)
    {
        for (int off = 0; off < numSamples; off += maxBlock)
        {
            const int n = juce::jmin (maxBlock, numSamples - off);
            juce::AudioBuffer<float> view (io.getArrayOfWritePointers(), io.getNumChannels(), off, n);
            process (view, n, s);
        }
        return;
    }

    const int n = numSamples;
    float* L = wet.getWritePointer (0);
    float* R = wet.getWritePointer (1);
    const double tailSamples = juce::jmax (0.2, (double) s.tailSec) * sr;
    const auto startElapsed = elapsed;

    // 1) voces
    if (playing) renderVoices (L, R, n, s);
    else { juce::FloatVectorOperations::clear (L, n); juce::FloatVectorOperations::clear (R, n); }

    // 2) filtro con barrido
    if (s.filtType > 0)
    {
        using T = juce::dsp::StateVariableTPTFilterType;
        filter.setType (s.filtType == 1 ? T::lowpass : s.filtType == 2 ? T::highpass : T::bandpass);
        filter.setResonance (juce::jlimit (0.3f, 4.0f, s.reso));       // resonancia limitada: nada chillon
        for (int i = 0; i < n; ++i)
        {
            if ((i & 15) == 0)
            {
                const double tf = juce::jmin (1.0, (startElapsed + i) / (tailSamples * 0.7));
                const double fc = s.cutStart * std::pow ((double) s.cutEnd / s.cutStart, tf);
                filter.setCutoffFrequency ((float) juce::jlimit (20.0, 0.45 * sr, fc));
            }
            L[i] = filter.processSample (0, L[i]);
            R[i] = filter.processSample (1, R[i]);
        }
    }

    // 3) saturacion con oversampling 2x (sin aliasing)
    driveSm.setTargetValue (s.drive);
    if (s.drive > 0.001f || driveSm.isSmoothing())
    {
        float* chans[2] = { L, R };
        juce::dsp::AudioBlock<float> block (chans, 2, (size_t) n);
        auto up = os->processSamplesUp (block);
        const int un = (int) up.getNumSamples();
        auto* uL = up.getChannelPointer (0);
        auto* uR = up.getChannelPointer (1);
        for (int i = 0; i < un; ++i)
        {
            if ((i & 1) == 0) driveSm.getNextValue();
            const float k = 1.0f + driveSm.getCurrentValue() * 9.0f;
            const float norm = 1.0f / std::sqrt (k);
            // un poco de asimetria = armonicos pares (mas "calido")
            uL[i] = std::tanh (k * uL[i] + 0.08f * k * uL[i] * uL[i]) * norm;
            uR[i] = std::tanh (k * uR[i] + 0.08f * k * uR[i] * uR[i]) * norm;
        }
        os->processSamplesDown (block);
    }

    // 4) compresor, crush, ring mod
    if (s.comp > 0.001f)
    {
        const float thr = -10.0f - 26.0f * s.comp, ratio = 2.0f + 8.0f * s.comp;
        const float makeup = -thr * (1.0f - 1.0f / ratio) * 0.55f;
        const float at = (float) std::exp (-1.0 / (0.002 * sr)), rl = (float) std::exp (-1.0 / (0.09 * sr));
        for (int i = 0; i < n; ++i)
        {
            const float x = juce::jmax (std::abs (L[i]), std::abs (R[i]));
            compEnv = x > compEnv ? at * compEnv + (1 - at) * x : rl * compEnv + (1 - rl) * x;
            const float db = juce::Decibels::gainToDecibels (compEnv, -100.0f);
            const float gr = db > thr ? (thr + (db - thr) / ratio) - db : 0.0f;
            const float g = juce::Decibels::decibelsToGain (gr + makeup);
            L[i] *= g; R[i] *= g;
        }
    }
    if (s.crush > 0.001f)
    {
        const int hold = 1 + (int) (s.crush * 15.0f);
        crushSmL.setLowpass (juce::jmin (12000.0, sr / hold * 0.45), sr);
        crushSmR.setLowpass (juce::jmin (12000.0, sr / hold * 0.45), sr);
        const float steps = std::exp2 (15.0f - s.crush * 11.0f);
        for (int i = 0; i < n; ++i)
        {
            if (crushCounter++ % hold == 0) { crushHoldL = L[i]; crushHoldR = R[i]; }
            L[i] = std::round (crushHoldL * steps) / steps;
            R[i] = std::round (crushHoldR * steps) / steps;
            // suaviza los escalones mas duros: lo-fi musical, sin "clicks" de sample-hold
            L[i] = crushSmL.lp (L[i]);
            R[i] = crushSmR.lp (R[i]);
        }
    }
    if (s.ringHz > 0.5f)
    {
        const double inc = juce::MathConstants<double>::twoPi * s.ringHz / sr;
        for (int i = 0; i < n; ++i)
        {
            const float m = (float) std::sin (ringPhase);
            ringPhase += inc; if (ringPhase > juce::MathConstants<double>::twoPi) ringPhase -= juce::MathConstants<double>::twoPi;
            L[i] = 0.35f * L[i] + 0.9f * L[i] * m;
            R[i] = 0.35f * R[i] + 0.9f * R[i] * m;
        }
    }

    // 5) eco: tiempo suavizado (sin clicks al cambiar), modulacion y tono en el feedback
    if (s.echoFb > 0.001f)
    {
        const int dLen = delay.getNumSamples();
        auto* dl = delay.getWritePointer (0);
        auto* dr = delay.getWritePointer (1);
        const float target = juce::jlimit (8.0f, (float) dLen - 4.0f, s.echoSamples);
        if (echoCur <= 0) echoCur = target;
        echoToneL.setLowpass (s.echoTone, sr); echoToneR.setLowpass (s.echoTone, sr);
        const double lfoInc = juce::MathConstants<double>::twoPi * 0.45 / sr;
        const float modDepth = s.echoMod * 0.004f * (float) sr;
        for (int i = 0; i < n; ++i)
        {
            echoCur += (target - echoCur) * 0.0006f;
            echoLfo += lfoInc; if (echoLfo > juce::MathConstants<double>::twoPi) echoLfo -= juce::MathConstants<double>::twoPi;
            float rp = (float) delayWrite - (echoCur + modDepth * (float) std::sin (echoLfo));
            while (rp < 0) rp += (float) dLen;
            const int i0 = (int) rp % dLen, i1 = (i0 + 1) % dLen;
            const float fr = rp - std::floor (rp);
            const float el = dl[i0] + fr * (dl[i1] - dl[i0]);
            const float er = dr[i0] + fr * (dr[i1] - dr[i0]);
            const float fl = std::tanh (echoToneL.lp (el) * s.echoFb);   // feedback suave, nunca se dispara
            const float fR = std::tanh (echoToneR.lp (er) * s.echoFb);
            if (s.pingpong) { dl[delayWrite] = 0.5f * (L[i] + R[i]) + fR; dr[delayWrite] = fl; }
            else            { dl[delayWrite] = L[i] + fl;                 dr[delayWrite] = R[i] + fR; }
            if (++delayWrite >= dLen) delayWrite = 0;
            L[i] += 0.8f * el;
            R[i] += 0.8f * er;
        }
    }
    else echoCur = 0;

    // 6) chorus estereo
    if (s.chorus > 0.001f)
    {
        const int cLen = chorusBuf.getNumSamples();
        auto* cl = chorusBuf.getWritePointer (0);
        auto* cr = chorusBuf.getWritePointer (1);
        const float ch = juce::jmin (1.0f, s.chorus);
        auto tap = [&] (const float* buf, double ph)
        {
            double rp = chorusWrite - (0.014 + 0.006 * std::sin (ph)) * sr;
            if (rp < 0) rp += cLen;
            const int a = (int) rp, b = (a + 1) % cLen;
            const float f = (float) (rp - a);
            return buf[a] + f * (buf[b] - buf[a]);
        };
        for (int i = 0; i < n; ++i)
        {
            cl[chorusWrite] = L[i]; cr[chorusWrite] = R[i];
            lfoPhase += juce::MathConstants<double>::twoPi * 0.8 / sr;
            if (lfoPhase > juce::MathConstants<double>::twoPi) lfoPhase -= juce::MathConstants<double>::twoPi;
            L[i] = L[i] * (1.0f - 0.4f * ch) + ch * tap (cl, lfoPhase);
            R[i] = R[i] * (1.0f - 0.4f * ch) + ch * tap (cr, lfoPhase + juce::MathConstants<double>::halfPi);
            if (++chorusWrite >= cLen) chorusWrite = 0;
        }
    }

    // 7) reverb FDN (freeze se activa cuando la palabra ya sono)
    if (s.revMix > 0.001f)
    {
        const bool frz = s.freeze && ! playing && playerEndAt >= 0 && elapsed + n - playerEndAt > (juce::int64) (0.12 * sr);
        reverb.process (L, R, n, s.revSize, s.revDamp, s.revPre, juce::jmin (1.0f, s.revMix), frz);
    }

    // 8) limpieza: quita graves que embarran la mezcla (HP 12 dB/oct, LOW-END ajustable)
    for (auto* f : { &hp1L, &hp1R, &hp2L, &hp2R }) f->setLowpass (s.lowCut, sr);
    for (int i = 0; i < n; ++i)
    {
        L[i] = hp2L.hp (hp1L.hp (L[i]));
        R[i] = hp2R.hp (hp1R.hp (R[i]));
    }

    // 9) envolvente de cola, duck, ancho y suma a la salida
    const double hold = tailSamples * 0.5;
    const float duckDown = (float) std::exp (-1.0 / (0.015 * sr)), duckUp = (float) std::exp (-1.0 / (0.25 * sr));
    const float relCoef  = (float) std::exp (-1.0 / (0.30 * sr));
    if (s.duckNow && ! playing && elapsed > (juce::int64) (0.05 * sr) && s.freeze)
        releasing = true;     // la congelacion se suelta cuando vuelve la voz

    gainSm.setTargetValue (s.gain);
    const int outCh = io.getNumChannels();
    for (int i = 0; i < n; ++i)
    {
        const double e = (double) (startElapsed + i);
        float env = e < hold ? 1.0f : (float) juce::jmax (0.0, 1.0 - (e - hold) / (tailSamples - hold));
        env *= env;
        const float target = s.duckNow ? 0.12f : 1.0f;
        duckGain = target + (target < duckGain ? duckDown : duckUp) * (duckGain - target);
        if (releasing) releaseGain *= relCoef;

        const float tw = (float) juce::jmin (1.0, e / (tailSamples * 0.5));
        widthSm.setTargetValue (s.widthStart + (s.width - s.widthStart) * tw);
        const float wdt = widthSm.getNextValue();
        const float g = env * duckGain * releaseGain * gainSm.getNextValue();
        const float m = 0.5f * (L[i] + R[i]), sd = 0.5f * (L[i] - R[i]) * wdt;
        const float l = (m + sd) * g, r = (m - sd) * g;
        if (outCh >= 2) { io.addSample (0, i, l); io.addSample (1, i, r); }
        else if (outCh == 1) io.addSample (0, i, 0.5f * (l + r));
    }
    elapsed += n;

    if ((elapsed > (juce::int64) tailSamples && ! playing) || releaseGain < 0.0005f)
    {
        active = playing = false;
        reverb.reset(); delay.clear(); chorusBuf.clear(); filter.reset(); os->reset();
        delayWrite = 0; echoCur = 0;
    }
}
