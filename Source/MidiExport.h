#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include "Engine/Generator.h"

namespace nocturne
{
enum ExportParts { PartChords = 1, PartBass = 2, PartMelody = 4, PartAll = 7 };

// Writes a .mid file (960 PPQ). Several parts => one track per part.
juce::File writeMidiFile (const Pattern& p, int parts, double bpm, const juce::File& file);

// Name like "NOCTURNE_Chords_Cm_NeoSoul_90bpm.mid"
juce::String exportFileName (const Pattern& p, int parts, int style, double bpm);
} // namespace nocturne
