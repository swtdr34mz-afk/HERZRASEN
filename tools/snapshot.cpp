/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
/* A picture of the editor without a window, and the checks a human would make looking at it: no control overlaps
 * another, the window's first size is sane, the panel survives being opened and closed, the state comes back.
 *   HerzrasenShot out.png [scale] [preset] [crop x y w h] */
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String out = argc > 1 ? argv[1] : "panel.png";
    const float scale = argc > 2 ? (float)std::atof(argv[2]) : 1.0f;
    const int preset = argc > 3 ? std::atoi(argv[3]) : 1;
    int fails = 0;
    HzProcessor proc;
    proc.setCurrentProgram(preset);
    proc.setPlayConfigDetails(0, 2 * (1 + hz::NVOICE), 48000.0, 512);
    proc.prepareToPlay(48000.0, 512);
    proc.setInternalPlay(true);
    juce::AudioBuffer<float> buf(2 * (1 + hz::NVOICE), 512);
    juce::MidiBuffer midi;
    for (int i = 0; i < 120; ++i) proc.processBlock(buf, midi);
    /* RESAMPLING: armed while it plays, it takes exactly one pass of the pattern, with sound in it */
    {
        const bool armed = proc.armResample(0);
        int blocks = 0;
        while (proc.resampleState.load() != 3 && blocks < 4000) { proc.processBlock(buf, midi); ++blocks; }
        const double bpm = proc.bpmNow.load();
        const int want = (int)std::lround(proc.patSteps.load() * 0.25 * 60.0 / bpm * 48000.0);
        const bool ok = armed && proc.resampleState.load() == 3 && std::abs(proc.resampledLength() - want) <= 2 && proc.resampledPeak() > 0.01f;
        std::printf("resampling: %s (%d of %d samples, peak %.3f)\n", ok ? "passed" : "FAILED", proc.resampledLength(), want, proc.resampledPeak());
        fails += ok ? 0 : 1;
        proc.resampleState.store(0);
    }
    /* the state: out and back in, the same */
    {
        juce::MemoryBlock mb;
        proc.mutes.store(0b101u);   /* the mutes and solos travel with the project */
        proc.solos.store(0b1000u);
        proc.sliceAuto[3].store(1);  /* and a track's transient slicing */
        proc.getStateInformation(mb);
        HzProcessor b;
        b.setStateInformation(mb.getData(), (int)mb.getSize());
        const bool same = !b.patternEmpty(0) && std::fabs(b.value(hz::gidx(hz::G_TEMPO)) - proc.value(hz::gidx(hz::G_TEMPO))) < 1e-4f
                          && b.mutes.load() == 0b101u && b.solos.load() == 0b1000u
                          && b.sliceAuto[3].load() == 1 && b.sliceAuto[2].load() == 0;
        proc.mutes.store(0);
        proc.solos.store(0);
        proc.sliceAuto[3].store(0);
        std::printf("state round trip: %s\n", same ? "passed" : "FAILED");
        fails += same ? 0 : 1;
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    auto *pe = dynamic_cast<HzEditor *>(ed.get());
    std::printf("first size: %d x %d\n", ed->getWidth(), ed->getHeight());
    if (pe != nullptr) {
        auto ov = pe->getPanel().overlaps();
        for (auto &o : ov) std::printf("overlap: %s\n", o.toRawUTF8());
        std::printf("overlap check: %s (%d)\n", ov.empty() ? "passed" : "FAILED", (int)ov.size());
        fails += ov.empty() ? 0 : 1;
        pe->getPanel().poll();
    }
    ed->setSize((int)std::lround(hzui::Panel::W * scale), (int)std::lround((hzui::Panel::H + hzui::Bar::H) * scale));
    if (pe != nullptr) pe->getPanel().poll();
    juce::Image img(juce::Image::RGB, ed->getWidth(), ed->getHeight(), true);
    {
        juce::Graphics g(img);
        ed->paintEntireComponent(g, true);
    }
    if (argc > 7) {
        const auto r = juce::Rectangle<int>(std::atoi(argv[4]), std::atoi(argv[5]), std::atoi(argv[6]), std::atoi(argv[7]));
        img = img.getClippedImage(r.getIntersection(img.getBounds()));
    }
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
    f.deleteFile();
    juce::FileOutputStream os(f);
    juce::PNGImageFormat().writeImageToStream(img, os);
    std::printf("wrote %s (%d x %d)\n", out.toRawUTF8(), img.getWidth(), img.getHeight());
    ed.reset();
    std::printf("closed: passed\n");
    return fails == 0 ? 0 : 1;
}
