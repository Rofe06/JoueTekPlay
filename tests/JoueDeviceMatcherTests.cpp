#include "midi/JoueDeviceMatcher.h"

namespace
{
juce::String utf8 (const char* text) { return juce::String (juce::CharPointer_UTF8 (text)); }

juce::Array<juce::MidiDeviceInfo> makeDevices (std::initializer_list<std::pair<juce::String, juce::String>> list)
{
    juce::Array<juce::MidiDeviceInfo> result;

    for (const auto& [name, identifier] : list)
        result.add ({ name, identifier });

    return result;
}

class JoueDeviceMatcherTests final : public juce::UnitTest
{
public:
    JoueDeviceMatcherTests() : juce::UnitTest ("JoueDeviceMatcher", "MIDI") {}

    void runTest() override
    {
        using namespace joue::matcher;

        beginTest ("normalise folds case, accents and punctuation");
        expectEquals (normalise (utf8 ("Jou\xc3\xa9 Play")), juce::String ("joueplay"));
        expectEquals (normalise (utf8 ("JOU\xc3\x89 PLAY MIDI 1")), juce::String ("joueplaymidi1"));
        expectEquals (normalise ("Joue-Play_2"), juce::String ("joueplay2"));

        beginTest ("recognises Joue Play port names across platforms");
        expect (isJouePlay (utf8 ("Jou\xc3\xa9 Play")));
        expect (isJouePlay ("JOUE PLAY"));
        expect (isJouePlay ("Joue Play MIDI 1"));
        expect (isJouePlay (utf8 ("Jou\xc3\xa9 Play:Jou\xc3\xa9 Play MIDI 1 24:0")));

        beginTest ("rejects other controllers");
        expect (! isJoueDevice ("Midi Through Port-0"));
        expect (! isJoueDevice ("Arturia KeyStep 37"));
        expect (! isJouePlay (utf8 ("Jou\xc3\xa9 Pro")));
        expect (isJoueDevice (utf8 ("Jou\xc3\xa9 Pro")));

        beginTest ("findJoueDevice prefers a Joue Play over other Joue devices");
        {
            const auto devices = makeDevices ({
                { "Midi Through Port-0", "14:0" },
                { utf8 ("Jou\xc3\xa9 Pro"), "20:0" },
                { utf8 ("Jou\xc3\xa9 Play"), "24:0" },
            });

            const auto found = findJoueDevice (devices);
            expect (found.has_value());
            expectEquals (found->identifier, juce::String ("24:0"));
        }

        beginTest ("the edit port is never picked as the main port");
        {
            const auto devices = makeDevices ({ { "Joue Edit", "24-1" }, { "Joue Play", "24-0" } });
            expectEquals (findJoueDevice (devices)->identifier, juce::String ("24-0"));
            expectEquals (findJoueEditPort (devices)->identifier, juce::String ("24-1"));
            expect (! findJoueDevice (makeDevices ({ { "Joue Edit", "24-1" } })).has_value());
        }

        beginTest ("findJoueDevice returns nothing without a Joue device");
        expect (! findJoueDevice (makeDevices ({ { "Midi Through Port-0", "14:0" } })).has_value());

        beginTest ("findDevice falls back to the name when the identifier changed");
        {
            const juce::MidiDeviceInfo wanted { "KeyStep", "20:0" };

            const auto replugged = makeDevices ({ { "Other", "21:0" }, { "KeyStep", "28:0" } });
            const auto found = findDevice (replugged, wanted);
            expect (found.has_value());
            expectEquals (found->identifier, juce::String ("28:0"));

            expect (! findDevice (makeDevices ({ { "Other", "21:0" } }), wanted).has_value());
        }
    }
};

JoueDeviceMatcherTests joueDeviceMatcherTests;
} // namespace
