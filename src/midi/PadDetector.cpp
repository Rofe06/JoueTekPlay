#include "PadDetector.h"

using joue::PadType;

PadDetector::~PadDetector()
{
    cancelPendingUpdate();
}

void PadDetector::setAutoDetect (bool enabled)
{
    JUCE_ASSERT_MESSAGE_THREAD

    if (autoDetect == enabled)
        return;

    autoDetect = enabled;

    if (autoDetect && lastDetected.source != Source::none && state.source != Source::manual)
        apply (lastDetected);
}

void PadDetector::selectManually (PadType pad)
{
    JUCE_ASSERT_MESSAGE_THREAD
    apply ({ pad, Source::manual, {} });
}

void PadDetector::boardChanged (bool connected, bool isJoue)
{
    JUCE_ASSERT_MESSAGE_THREAD

    inferFromChannel = connected && isJoue;

    if (connected)
        return;

    // Board unplugged: what was detected is no longer valid.
    notificationReceived = false;
    lastInferredPad = noPad;
    lastDetected = {};

    if (state.source == Source::notification || state.source == Source::channel)
        apply ({});
}

void PadDetector::handleMidi (JoueDevice::Port port, const juce::MidiMessage& message)
{
    if (port == JoueDevice::Port::edit && message.isSysEx())
    {
        if (auto notification = joue::protocol::parsePadNotification (message.getSysExData(),
                                                                      message.getSysExDataSize()))
        {
            {
                const juce::SpinLock::ScopedLockType lock (notificationLock);
                pendingNotification = std::move (notification);
            }

            notificationReceived = true;
            triggerAsyncUpdate();
        }

        return;
    }

    if (port != JoueDevice::Port::main || ! message.isNoteOn()
        || ! inferFromChannel || notificationReceived)
        return;

    const auto pad = joue::protocol::padTypeFromChannel (message.getChannel());

    if (pad == PadType::unknown)
        return;

    // Only wake the message thread when the inferred pad changes.
    if (lastInferredPad.exchange (static_cast<int> (pad)) != static_cast<int> (pad))
    {
        pendingInferredPad = static_cast<int> (pad);
        triggerAsyncUpdate();
    }
}

void PadDetector::handleAsyncUpdate()
{
    std::optional<joue::protocol::PadNotification> notification;

    {
        const juce::SpinLock::ScopedLockType lock (notificationLock);
        std::swap (notification, pendingNotification);
    }

    const auto inferred = pendingInferredPad.exchange (noPad);

    if (notification.has_value())
    {
        const auto pad = joue::protocol::padTypeFromId (notification->padId);

        DBG ("PadDetector: board reports pad '" << notification->padId << "' -> " << joue::toString (pad));

        lastDetected = { pad, Source::notification, notification->padId };

        if (autoDetect)
            apply (lastDetected);

        return;
    }

    if (inferred != noPad && lastDetected.source != Source::notification)
    {
        const auto pad = static_cast<PadType> (inferred);

        DBG ("PadDetector: pad inferred from MIDI channel -> " << joue::toString (pad));

        lastDetected = { pad, Source::channel, {} };

        if (autoDetect && state.source != Source::manual)
            apply (lastDetected);
    }
}

void PadDetector::apply (const State& newState)
{
    if (newState == state)
        return;

    state = newState;
    listeners.call ([this] (Listener& l) { l.padChanged (state); });
}
