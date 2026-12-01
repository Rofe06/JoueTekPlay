#include "PadProtocol.h"

namespace joue
{
juce::String toString (PadType type)
{
    switch (type)
    {
        case PadType::none:    return "None";
        case PadType::piano:   return "Piano";
        case PadType::drum:    return "Drum";
        case PadType::guitar:  return "Guitar";
        case PadType::keys:    return "Keys";
        case PadType::unknown: return "Unknown";
    }

    return {};
}

PadType padTypeFromString (const juce::String& text)
{
    for (auto type : selectablePads)
        if (text == toString (type))
            return type;

    return PadType::none;
}
} // namespace joue

namespace joue::protocol
{
namespace
{
constexpr juce::uint8 universalNonRealTime = 0x7E;
constexpr juce::uint8 fileDump             = 0x07;
constexpr juce::uint8 fileDumpHeader       = 0x01;

// 7E <dev> 07 01 <src> <type x4> <length x4> <name...>
constexpr int typeOffset = 5;
constexpr int nameOffset = 13;
} // namespace

std::optional<PadNotification> parsePadNotification (const juce::uint8* data, int size)
{
    if (data == nullptr || size < nameOffset)
        return std::nullopt;

    if (data[0] != universalNonRealTime || data[2] != fileDump || data[3] != fileDumpHeader)
        return std::nullopt;

    if (std::memcmp (data + typeOffset, "BIN ", 4) != 0)
        return std::nullopt;

    juce::String name;

    for (int i = nameOffset; i < size; ++i)
    {
        if (data[i] < 0x20 || data[i] > 0x7E)
            return std::nullopt;

        name << juce::String::charToString (static_cast<juce::juce_wchar> (data[i]));
    }

    if (! name.containsChar ('_'))
        return std::nullopt;

    return PadNotification { name.upToFirstOccurrenceOf ("_", false, false),
                             name.fromFirstOccurrenceOf ("_", false, false) };
}

PadType padTypeFromId (const juce::String& padId)
{
    if (padId.isEmpty())
        return PadType::none;

    // The first two digits identify the pad model (one capture per pad so far).
    const auto model = padId.substring (0, 2);

    if (model == "22") return PadType::piano;
    if (model == "23") return PadType::keys;
    if (model == "24") return PadType::guitar;
    if (model == "25") return PadType::drum;

    return PadType::unknown;
}

PadType padTypeFromChannel (int midiChannel)
{
    switch (midiChannel)
    {
        case 1:  return PadType::drum;
        case 2:  return PadType::guitar;
        case 10: return PadType::keys;
        case 12: return PadType::piano;
        default: return PadType::unknown;
    }
}
} // namespace joue::protocol
