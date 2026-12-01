#include "JoueDeviceMatcher.h"

namespace joue::matcher
{
juce::String normalise (const juce::String& name)
{
    const auto folded = name.replace (juce::CharPointer_UTF8 ("\xc3\xa9"), "e")   // é
                            .replace (juce::CharPointer_UTF8 ("\xc3\x89"), "e")   // É
                            .toLowerCase();

    juce::String result;

    for (auto c : folded)
        if (juce::CharacterFunctions::isLetterOrDigit (c))
            result << juce::String::charToString (c);

    return result;
}

bool isJoueDevice (const juce::String& name)
{
    return normalise (name).contains ("joue");
}

bool isJouePlay (const juce::String& name)
{
    return normalise (name).contains ("joueplay");
}

bool isJoueEditPort (const juce::String& name)
{
    const auto n = normalise (name);
    return n.contains ("joue") && n.contains ("edit");
}

std::optional<juce::MidiDeviceInfo> findJoueDevice (const juce::Array<juce::MidiDeviceInfo>& devices)
{
    for (const auto& d : devices)
        if (isJouePlay (d.name) && ! isJoueEditPort (d.name))
            return d;

    for (const auto& d : devices)
        if (isJoueDevice (d.name) && ! isJoueEditPort (d.name))
            return d;

    return std::nullopt;
}

std::optional<juce::MidiDeviceInfo> findJoueEditPort (const juce::Array<juce::MidiDeviceInfo>& devices)
{
    for (const auto& d : devices)
        if (isJoueEditPort (d.name))
            return d;

    return std::nullopt;
}

std::optional<juce::MidiDeviceInfo> findDevice (const juce::Array<juce::MidiDeviceInfo>& devices,
                                                const juce::MidiDeviceInfo& wanted)
{
    for (const auto& d : devices)
        if (d.identifier == wanted.identifier)
            return d;

    for (const auto& d : devices)
        if (d.name == wanted.name)
            return d;

    return std::nullopt;
}
} // namespace joue::matcher
