#include "JoueDevice.h"

#include "JoueDeviceMatcher.h"

namespace
{
// If a device is present but cannot be opened yet (common right after plugging it in),
// try again periodically instead of waiting for the next device-list change.
constexpr int retryIntervalMs = 1000;
} // namespace

JoueDevice::JoueDevice (Receiver* r)
    : receiver (r)
{
}

JoueDevice::~JoueDevice()
{
    deviceListConnection.reset();
    stopTimer();
    close();
}

void JoueDevice::start()
{
    deviceListConnection = juce::MidiDeviceListConnection::make ([this] { refresh(); });
    refresh();
}

void JoueDevice::selectAutomatic()
{
    mode = Mode::automatic;
    refresh();
    notify();
}

void JoueDevice::selectManual (const juce::MidiDeviceInfo& input)
{
    mode = Mode::manual;
    manualSelection = input;
    refresh();
    notify();
}

std::optional<juce::MidiDeviceInfo> JoueDevice::findTarget() const
{
    if (mode == Mode::automatic)
        return joue::matcher::findJoueDevice (availableInputs);

    return joue::matcher::findDevice (availableInputs, manualSelection);
}

void JoueDevice::refresh()
{
    JUCE_ASSERT_MESSAGE_THREAD

    const auto previousInputs = availableInputs;
    const auto previousIdentifier = status.input.identifier;

    availableInputs = juce::MidiInput::getAvailableDevices();
    const auto target = findTarget();

    const auto alreadyOpen = midiInput != nullptr
                          && target.has_value()
                          && midiInput->getIdentifier() == target->identifier;

    if (! alreadyOpen)
    {
        close();

        if (target.has_value())
            open (*target);
    }

    // Keep retrying while a target exists but could not be opened.
    if (target.has_value() && midiInput == nullptr)
        startTimer (retryIntervalMs);
    else
        stopTimer();

    if (availableInputs != previousInputs || status.input.identifier != previousIdentifier)
        notify();
}

void JoueDevice::open (const juce::MidiDeviceInfo& input)
{
    midiInput = juce::MidiInput::openDevice (input.identifier, this);

    if (midiInput == nullptr)
    {
        DBG ("JoueDevice: cannot open MIDI input " << input.name);
        return;
    }

    midiInput->start();

    // The output port of the same device, used later for SysEx requests.
    for (const auto& out : juce::MidiOutput::getAvailableDevices())
    {
        if (out.name == input.name)
        {
            midiOutput = juce::MidiOutput::openDevice (out.identifier);
            break;
        }
    }

    status.connected  = true;
    status.isJoue     = joue::matcher::isJoueDevice (input.name);
    status.hasOutput  = midiOutput != nullptr;
    status.input      = input;

    DBG ("JoueDevice: connected to " << input.name << " [" << input.identifier << "]");
}

void JoueDevice::close()
{
    if (midiInput != nullptr)
    {
        midiInput->stop();
        DBG ("JoueDevice: disconnected from " << status.input.name);
    }

    midiInput = nullptr;
    midiOutput = nullptr;
    status = {};
}

bool JoueDevice::sendMessage (const juce::MidiMessage& message)
{
    if (midiOutput == nullptr)
        return false;

    midiOutput->sendMessageNow (message);
    return true;
}

void JoueDevice::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& message)
{
    receivedCount.fetch_add (1, std::memory_order_relaxed);

    if (message.getRawDataSize() <= 3)
    {
        const auto* data = message.getRawData();
        uint32_t packed = 0;

        for (int i = 0; i < message.getRawDataSize(); ++i)
            packed |= static_cast<uint32_t> (data[i]) << (8 * (2 - i));

        lastShortMessage.store (packed, std::memory_order_relaxed);
    }

    if (receiver != nullptr)
        receiver->handleMidi (message);
}

void JoueDevice::timerCallback()
{
    refresh();
}

void JoueDevice::notify()
{
    listeners.call ([] (Listener& l) { l.joueDeviceChanged(); });
}
