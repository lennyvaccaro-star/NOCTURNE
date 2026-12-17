#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

// A small electric-piano-ish FM voice, only used to audition the generated MIDI
// directly inside the plugin. The real sound comes from whatever the MIDI is routed to.
namespace nocturne
{
struct PreviewSound : public juce::SynthesiserSound
{
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

class PreviewVoice : public juce::SynthesiserVoice
{
public:
    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<PreviewSound*> (s) != nullptr; }

    void startNote (int note, float velocity, juce::SynthesiserSound*, int) override
    {
        freq = juce::MidiMessage::getMidiNoteInHertz (note);
        level = 0.10f + 0.16f * velocity;
        // lower notes a bit softer so the bass doesn't take over
        if (note < 48) level *= 0.8f;
        phase = modPhase = 0.0;
        env.setSampleRate (getSampleRate());
        env.setParameters ({ 0.004f, 1.6f, 0.22f, 0.35f });
        env.noteOn();
        modEnv = 1.0f;
        modDecay = std::exp (-1.0f / (0.35f * (float) getSampleRate()));
    }

    void stopNote (float, bool allowTailOff) override
    {
        if (allowTailOff) env.noteOff();
        else { env.reset(); clearCurrentNote(); }
    }

    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}

    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int num) override
    {
        if (! isVoiceActive()) return;
        const double sr = getSampleRate();
        const double inc = juce::MathConstants<double>::twoPi * freq / sr;
        for (int i = 0; i < num; ++i)
        {
            const float e = env.getNextSample();
            const float index = 0.25f + 2.2f * modEnv;
            modEnv *= modDecay;
            const float mod = (float) std::sin (modPhase) * index;
            float s = (float) std::sin (phase + mod) * 0.85f + (float) std::sin (2.0 * phase) * 0.08f * modEnv;
            s *= e * level;
            phase += inc;
            modPhase += inc; // ratio 1:1 -> tine-like
            if (phase > 1.0e4) { phase = std::fmod (phase, juce::MathConstants<double>::twoPi); modPhase = std::fmod (modPhase, juce::MathConstants<double>::twoPi); }
            for (int ch = 0; ch < out.getNumChannels(); ++ch)
                out.addSample (ch, start + i, s);
            if (! env.isActive()) { clearCurrentNote(); break; }
        }
    }

private:
    double freq = 440, phase = 0, modPhase = 0;
    float level = 0.2f, modEnv = 1.0f, modDecay = 0.999f;
    juce::ADSR env;
};
} // namespace nocturne
