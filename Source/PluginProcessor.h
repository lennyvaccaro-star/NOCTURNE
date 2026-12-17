#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <memory>
#include "Engine/Generator.h"
#include "PreviewSynth.h"

class NocturneProcessor : public juce::AudioProcessor,
                          private juce::AudioProcessorValueTreeState::Listener,
                          private juce::AsyncUpdater
{
public:
    NocturneProcessor();
    ~NocturneProcessor() override;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "NOCTURNE"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    juce::AudioProcessorValueTreeState apvts;

    // message-thread API (editor)
    std::shared_ptr<const nocturne::Pattern> getPattern() const { return pattern; }
    nocturne::Settings currentSettings() const;
    void newChords();
    void newMelody();
    void newAll();
    void undo();
    bool canUndo() const { return ! history.empty(); }

    // hand-picked chords (optional)
    void setChordOverride (const nocturne::ChordOverride& ov);
    void clearChordOverride (double start);
    void resetChordOverride (double start);   // back to the generated chord (undoable)

    void setPreviewPlaying (bool shouldPlay);
    bool isPreviewPlaying() const { return previewPlaying.load(); }
    double getPlayheadBeat() const { return playheadBeat.load(); }  // -1 when stopped
    double getBpm() const { return lastBpm.load(); }

    std::function<void()> onPatternChanged; // called on the message thread

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String& id, float) override
    {
        if (id == "humanize") humanizeSeed.store (randomSeed()); // a new roll of the dice each time
        triggerAsyncUpdate();
    }
    void handleAsyncUpdate() override { regenerate(); }
    void regenerate();
    void pushHistory();
    static uint32_t randomSeed();

    uint32_t chordSeed = 1, melodySeed = 1;
    std::atomic<uint32_t> humanizeSeed { 1 };
    std::vector<nocturne::ChordOverride> overrides;
    struct Snapshot { uint32_t chordSeed, melodySeed; std::vector<nocturne::ChordOverride> overrides; };
    std::vector<Snapshot> history;

    std::shared_ptr<const nocturne::Pattern> pattern;               // message thread
    std::vector<std::shared_ptr<const nocturne::Pattern>> retired;  // freed on the message thread only

    juce::SpinLock patternLock;
    std::shared_ptr<const nocturne::Pattern> pendingPattern;  // guarded by patternLock
    std::atomic<bool> patternDirty { false };
    std::shared_ptr<const nocturne::Pattern> audioPattern;    // audio thread only

    // transport
    struct Active { int note, channel; double endBeat; };
    std::vector<Active> active;
    bool wasPlaying = false;
    double lastEndBeat = -1.0;
    double internalBeat = 0.0;
    std::atomic<bool> previewPlaying { false }, previewRestart { false };
    std::atomic<double> playheadBeat { -1.0 }, lastBpm { 90.0 };
    double sampleRate = 44100.0;

    juce::Synthesiser synth;
    juce::MidiBuffer synthMidi;

    std::atomic<float>* pOutChords = nullptr;
    std::atomic<float>* pOutBass = nullptr;
    std::atomic<float>* pOutMelody = nullptr;
    std::atomic<float>* pPreview = nullptr;
    std::atomic<float>* pPreviewVol = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NocturneProcessor)
};
