#include "midi/PadProtocol.h"

#include <vector>

namespace
{
using namespace joue;
using namespace joue::protocol;

// Bytes captured from a Joué Play (docs/PROTOCOL.md), without the F0/F7 framing.
std::vector<juce::uint8> notification (const char* padId)
{
    std::vector<juce::uint8> bytes { 0x7E, 0x01, 0x07, 0x01, 0x01,
                                     'B', 'I', 'N', ' ', 0x00, 0x00, 0x00, 0x00,
                                     'I', 'F', 'O', '2', '3', '_' };

    for (auto* c = padId; *c != 0; ++c)
        bytes.push_back (static_cast<juce::uint8> (*c));

    return bytes;
}

std::optional<PadNotification> parse (const std::vector<juce::uint8>& bytes)
{
    return parsePadNotification (bytes.data(), static_cast<int> (bytes.size()));
}

class PadProtocolTests final : public juce::UnitTest
{
public:
    PadProtocolTests() : juce::UnitTest ("PadProtocol", "MIDI") {}

    void runTest() override
    {
        beginTest ("parses the pad notification sent when a pad is put on");
        {
            const auto n = parse (notification ("22031500"));
            expect (n.has_value());
            expectEquals (n->boardTag, juce::String ("IFO23"));
            expectEquals (n->padId, juce::String ("22031500"));
        }

        beginTest ("parses the notification sent when a pad is removed");
        {
            const auto n = parse (notification (""));
            expect (n.has_value());
            expect (n->padId.isEmpty());
            expect (padTypeFromId (n->padId) == PadType::none);
        }

        beginTest ("maps the captured pad ids");
        expect (padTypeFromId (parse (notification ("22031500"))->padId) == PadType::piano);
        expect (padTypeFromId (parse (notification ("25031600"))->padId) == PadType::drum);
        expect (padTypeFromId (parse (notification ("24031400"))->padId) == PadType::guitar);
        expect (padTypeFromId (parse (notification ("23031300"))->padId) == PadType::keys);
        expect (padTypeFromId ("99000000") == PadType::unknown);

        beginTest ("rejects other SysEx");
        {
            const std::vector<juce::uint8> identityRequest { 0x7E, 0x7F, 0x06, 0x01 };
            expect (! parse (identityRequest).has_value());

            auto otherType = notification ("22031500");
            otherType[5] = 'T';
            expect (! parse (otherType).has_value());

            auto notADumpHeader = notification ("22031500");
            notADumpHeader[3] = 0x02;
            expect (! parse (notADumpHeader).has_value());

            auto binaryName = notification ("22031500");
            binaryName.push_back (0x05);
            expect (! parse (binaryName).has_value());

            expect (! parsePadNotification (nullptr, 0).has_value());
        }

        beginTest ("infers the pad from the MIDI channel");
        expect (padTypeFromChannel (1)  == PadType::drum);
        expect (padTypeFromChannel (2)  == PadType::guitar);
        expect (padTypeFromChannel (10) == PadType::keys);
        expect (padTypeFromChannel (12) == PadType::piano);
        expect (padTypeFromChannel (5)  == PadType::unknown);

        beginTest ("pad names round-trip");
        for (auto pad : selectablePads)
            expect (padTypeFromString (toString (pad)) == pad);

        expect (padTypeFromString ("garbage") == PadType::none);
    }
};

PadProtocolTests padProtocolTests;
} // namespace
