// Offline host test: runs the processor with a fake transport and renders the editor to PNG.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/MidiExport.h"

struct FakeHead : juce::AudioPlayHead {
  double ppq = 0, bpm = 90; bool playing = true;
  juce::Optional<PositionInfo> getPosition() const override {
    PositionInfo i; i.setBpm(bpm); i.setIsPlaying(playing); i.setPpqPosition(ppq); return i; }
};

int main (int argc, char** argv) {
  juce::ScopedJuceInitialiser_GUI init;
  NocturneProcessor p;
  FakeHead head; p.setPlayHead(&head);
  const double sr = 48000; const int bs = 512;
  p.prepareToPlay(sr, bs);
  juce::AudioBuffer<float> buf(2, bs); juce::MidiBuffer midi;
  auto pat = p.getPattern();
  int ons[17] = {0}, offs[17] = {0}; float peak = 0;
  const double L = pat->lengthBeats;
  const int blocks = (int) std::ceil((L * 2 * 60.0 / head.bpm) * sr / bs); // two loops
  for (int b = 0; b < blocks; ++b) {
    head.ppq = b * bs * head.bpm / (60.0 * sr);
    midi.clear(); p.processBlock(buf, midi);
    for (auto m : midi) { auto msg = m.getMessage(); if (msg.isNoteOn()) ons[msg.getChannel()]++; else if (msg.isNoteOff()) offs[msg.getChannel()]++; }
    peak = std::max(peak, buf.getMagnitude(0, 0, bs));
  }
  head.playing = false; midi.clear(); p.processBlock(buf, midi);
  for (auto m : midi) { auto msg = m.getMessage(); if (msg.isNoteOff()) offs[msg.getChannel()]++; }
  printf("pattern: %zu chord notes, %zu bass, %zu melody per loop (L=%.0f beats)\n", pat->chordNotes.size(), pat->bassNotes.size(), pat->melody.size(), L);
  for (int c = 1; c <= 3; ++c) printf("ch%d: %d on / %d off\n", c, ons[c], offs[c]);
  printf("preview audio peak: %.3f\n", peak);

  // export
  auto f = juce::File("/tmp/nocturne_test.mid");
  nocturne::writeMidiFile(*pat, nocturne::PartAll, 90, f);
  juce::MidiFile mf; juce::FileInputStream in(f); mf.readFrom(in);
  printf("midi file: %d tracks, %lld bytes\n", mf.getNumTracks(), (long long) f.getSize());

  // editor snapshot
  {
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    head.playing = true; head.ppq = 5.3; midi.clear(); p.processBlock(buf, midi);
    auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 2.0f);
    juce::File out(argc > 1 ? argv[1] : "/tmp/nocturne_ui.png"); out.deleteFile();
    juce::FileOutputStream os(out); juce::PNGImageFormat().writeImageToStream(img, os);
    printf("snapshot written\n");
  }
  p.setPlayHead(nullptr);
  return 0;
}
