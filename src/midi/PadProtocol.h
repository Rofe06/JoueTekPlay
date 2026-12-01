#pragma once

#include <juce_core/juce_core.h>

#include <optional>

/** The Joué Play pads (plastic overlays recognised by the board) and how the board
    reports them. See docs/PROTOCOL.md for the captures this is based on.
*/
namespace joue
{
    enum class PadType
    {
        none,     // no pad on the board
        piano,
        drum,
        guitar,
        keys,
        unknown   // a pad was reported but its identifier is not known
    };

    /** Pads that can be chosen manually, in UI order. */
    inline constexpr PadType selectablePads[] { PadType::piano, PadType::drum, PadType::guitar, PadType::keys };

    juce::String toString (PadType);
    PadType padTypeFromString (const juce::String&);   // inverse of toString, none if not recognised
} // namespace joue

namespace joue::protocol
{
    /** Content of the SysEx the board sends on its "Joue Edit" port when a pad is put
        on or removed. It is a Universal SysEx "File Dump Header":

            F0 7E <dev> 07 01 <src> 'B' 'I' 'N' ' ' 00 00 00 00 'I' 'F' 'O' '2' '3' '_' <pad id...> F7

        The pad id is empty when the pad has been removed.
    */
    struct PadNotification
    {
        juce::String boardTag;   // part before '_' ("IFO23")
        juce::String padId;      // part after '_' ("22031500"), empty when no pad
    };

    /** Parses a SysEx payload, without the F0/F7 framing (juce::MidiMessage::getSysExData()). */
    std::optional<PadNotification> parsePadNotification (const juce::uint8* data, int size);

    /** Maps the pad id from a PadNotification to a pad type. */
    PadType padTypeFromId (const juce::String& padId);

    /** Fallback when no notification was received (e.g. the pad was already on the board
        when the app started): each pad plays on its own MIDI channel (1-16).
    */
    PadType padTypeFromChannel (int midiChannel);
} // namespace joue::protocol
