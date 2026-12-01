#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

#include <optional>

/** Pure helpers to recognise a Joué Play among the MIDI ports reported by the OS.

    Port names differ between platforms and drivers (e.g. "Joué Play", "JOUE PLAY",
    "Joue Play MIDI 1" on ALSA), so names are compared in a normalised form:
    lower case, accents folded, only letters and digits kept.
*/
namespace joue::matcher
{
    /** "Joué Play MIDI 1" -> "joueplaymidi1" */
    juce::String normalise (const juce::String& name);

    /** True if the port looks like any Joué instrument. */
    bool isJoueDevice (const juce::String& name);

    /** True if the port looks like a Joué Play specifically. */
    bool isJouePlay (const juce::String& name);

    /** True for the board's secondary "Joue Edit" port, which carries the pad SysEx
        notifications but no notes.
    */
    bool isJoueEditPort (const juce::String& name);

    /** Picks the best Joué port to play from: a Joué Play first, then any other Joué
        device. Edit ports are never picked.
    */
    std::optional<juce::MidiDeviceInfo> findJoueDevice (const juce::Array<juce::MidiDeviceInfo>& devices);

    /** Finds the edit port of a connected Joué board. */
    std::optional<juce::MidiDeviceInfo> findJoueEditPort (const juce::Array<juce::MidiDeviceInfo>& devices);

    /** Finds a previously selected device. The identifier is tried first; the name is
        used as a fallback because some backends (ALSA) assign a new identifier when
        the device is plugged back in.
    */
    std::optional<juce::MidiDeviceInfo> findDevice (const juce::Array<juce::MidiDeviceInfo>& devices,
                                                    const juce::MidiDeviceInfo& wanted);
} // namespace joue::matcher
