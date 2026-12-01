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
    const auto previousHasEditPort = status.hasEditPort;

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

    openEditPortIfNeeded();

    // Keep retrying while a target exists but could not be opened.
    const auto editMissing = status.isJoue && editInput == nullptr
                          && joue::matcher::findJoueEditPort (availableInputs).has_value();

    if ((target.has_value() && midiInput == nullptr) || editMissing)
        startTimer (retryIntervalMs);
    else
        stopTimer();

    if (availableInputs != previousInputs || status.input.identifier != previousIdentifier
        || status.hasEditPort != previousHasEditPort)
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

void JoueDevice::openEditPortIfNeeded()
{
    if (! status.isJoue || editInput != nullptr)
        return;

    const auto edit = joue::matcher::findJoueEditPort (availableInputs);

    if (! edit.has_value())
        return;

    editInput = juce::MidiInput::openDevice (edit->identifier, this);

    if (editInput == nullptr)
    {
        DBG ("JoueDevice: cannot open edit port " << edit->name);
        return;
    }

    editInputForCallback.store (editInput.get());
    editInput->start();
    status.hasEditPort = true;
    DBG ("JoueDevice: edit port opened " << edit->name << " [" << edit->identifier << "]");
}

void JoueDevice::close()
{
    if (editInput != nullptr)
        editInput->stop();

    editInputForCallback.store (nullptr);

    if (midiInput != nullptr)
    {
        midiInput->stop();
        DBG ("JoueDevice: disconnected from " << status.input.name);
    }

    editInput = nullptr;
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

void JoueDevice::handleIncomingMidiMessage (juce::MidiInput* source, const juce::MidiMessage& message)
{
    const auto port = (source != nullptr && source == editInputForCallback.load()) ? Port::edit : Port::main;

    if (receiver != nullptr)
        receiver->handleMidi (port, message);

    if (port == Port::edit)
        return;

    receivedCount.fetch_add (1, std::memory_order_relaxed);

    if (message.getRawDataSize() <= 3)
    {
        const auto* data = message.getRawData();
        uint32_t packed = 0;

        for (int i = 0; i < message.getRawDataSize(); ++i)
            packed |= static_cast<uint32_t> (data[i]) << (8 * (2 - i));

        lastShortMessage.store (packed, std::memory_order_relaxed);
    }
}

void JoueDevice::timerCallback()
{
    refresh();
}

void JoueDevice::notify()
{
    listeners.call ([] (Listener& l) { l.joueDeviceChanged(); });
}
