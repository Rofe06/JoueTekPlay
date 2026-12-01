#pragma once

#include "JoueDevice.h"
#include "PadProtocol.h"

#include <atomic>

/** Tracks which pad is on the Joué Play.

    Detection (when enabled):
    1. The SysEx notification the board sends on its edit port when a pad is put on or
       removed. This is authoritative.
    2. Fallback, until a notification is received: the MIDI channel of incoming notes.
       Needed because the board sends nothing for a pad that was already on it when the
       app started.

    A pad can always be selected manually (plan B). A manual choice holds until the next
    notification, i.e. until a pad is physically changed. With detection disabled, only
    manual choices are applied.

    handleMidi() is called on the MIDI thread; everything else on the message thread,
    where listeners are notified.
*/
class PadDetector final : public JoueDevice::Receiver,
                          private juce::AsyncUpdater
{
public:
    enum class Source
    {
        none,          // nothing known yet
        notification,  // board SysEx
        channel,       // inferred from the MIDI channel
        manual         // chosen by the user
    };

    struct State
    {
        joue::PadType pad = joue::PadType::none;
        Source source = Source::none;
        juce::String padId;   // raw id from the board, when known

        bool operator== (const State&) const = default;
    };

    struct Listener
    {
        virtual ~Listener() = default;
        virtual void padChanged (const State&) = 0;
    };

    PadDetector() = default;
    ~PadDetector() override;

    void setAutoDetect (bool enabled);
    bool isAutoDetect() const noexcept { return autoDetect; }

    void selectManually (joue::PadType);

    /** Call when the connected MIDI device changes. Channel inference only runs for a
        Joué board, and the detected pad is forgotten when the board goes away.
    */
    void boardChanged (bool connected, bool isJoue);

    const State& getState() const noexcept { return state; }

    void addListener (Listener* l)    { listeners.add (l); }
    void removeListener (Listener* l) { listeners.remove (l); }

    // JoueDevice::Receiver (MIDI thread)
    void handleMidi (JoueDevice::Port, const juce::MidiMessage&) override;

private:
    void handleAsyncUpdate() override;
    void apply (const State&);

    static constexpr int noPad = -1;

    // Message thread
    State state;
    State lastDetected;   // kept while detection is disabled, re-applied when enabled
    bool autoDetect = true;
    juce::ListenerList<Listener> listeners;

    // Shared with the MIDI thread
    std::atomic<bool> inferFromChannel { false };
    std::atomic<bool> notificationReceived { false };
    std::atomic<int> lastInferredPad { noPad };
    std::atomic<int> pendingInferredPad { noPad };

    juce::SpinLock notificationLock;
    std::optional<joue::protocol::PadNotification> pendingNotification;   // guarded by notificationLock

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PadDetector)
};
