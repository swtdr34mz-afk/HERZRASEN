/* SwtdLink.h - SWTD Link: how a SWTD drum machine tells a host (D4WN) what it is made of.
 *
 * The plugin adds a child SWTDLINK to its saved state (getStateInformation). A host reads it from the state
 * and needs no other channel. Version 1:
 *
 *   <SWTDLINK version="1" daw="daw">
 *     <VOICE name="BASS DRUM" note="36" params="BD LEVEL|BD TUNE|..." len="16" steps="100,0,0,0,..."/>
 *     ...
 *   </SWTDLINK>
 *
 *   name    the voice's name, as on the panel
 *   note    the MIDI note that plays it
 *   params  the host names of its knobs (getParameterName), "|" between them; the host finds the knob by name
 *   len     the playing pattern's length for this voice, in steps
 *   steps   one velocity per step (1..127), 0 = no trig: the pattern that plays now
 *   daw     the name of the state property that quiets the plugin's own sequencer (MIDI notes play the voices).
 *           A host that plays the pattern itself sets it to 1 and loads the state back, once.
 *
 * Change it here only (swtd-common), then copy it to every plugin (tools/sync.sh). */
#pragma once
#include <juce_data_structures/juce_data_structures.h>
#include <vector>

namespace swtd::link
{
struct Voice
{
    juce::String name;
    int note = 36;
    juce::StringArray params;
    int length = 16;
    std::vector<int> steps;   /* velocity per step, 0 = none */
};

inline const juce::Identifier tag { "SWTDLINK" };

/* plugin side: add to the state before it is saved */
inline void write (juce::ValueTree& state, const std::vector<Voice>& voices, const juce::String& dawProperty)
{
    juce::ValueTree t (tag);
    t.setProperty ("version", 1, nullptr);
    if (dawProperty.isNotEmpty()) t.setProperty ("daw", dawProperty, nullptr);
    for (auto& v : voices)
    {
        juce::ValueTree c ("VOICE");
        c.setProperty ("name", v.name, nullptr);
        c.setProperty ("note", v.note, nullptr);
        c.setProperty ("params", v.params.joinIntoString ("|"), nullptr);
        c.setProperty ("len", v.length, nullptr);
        juce::StringArray st;
        for (int x : v.steps) st.add (juce::String (x));
        c.setProperty ("steps", st.joinIntoString (","), nullptr);
        t.addChild (c, -1, nullptr);
    }
    state.removeChild (state.getChildWithName (tag), nullptr);
    state.addChild (t, -1, nullptr);
}

/* host side: the voices, empty when the plugin has no SWTD Link */
inline std::vector<Voice> read (const juce::ValueTree& state)
{
    std::vector<Voice> out;
    auto t = state.getChildWithName (tag);
    if (! t.isValid() || (int) t["version"] < 1) return out;
    for (auto c : t)
    {
        if (! c.hasType ("VOICE")) continue;
        Voice v;
        v.name = c["name"].toString();
        v.note = juce::jlimit (0, 127, (int) c["note"]);
        v.params = juce::StringArray::fromTokens (c["params"].toString(), "|", {});
        v.params.removeEmptyStrings();
        v.length = juce::jlimit (1, 512, (int) c.getProperty ("len", 16));
        for (auto& s : juce::StringArray::fromTokens (c["steps"].toString(), ",", {}))
            v.steps.push_back (juce::jlimit (0, 127, s.getIntValue()));
        out.push_back (std::move (v));
    }
    return out;
}

inline juce::String dawProperty (const juce::ValueTree& state) { return state.getChildWithName (tag)["daw"].toString(); }
}
