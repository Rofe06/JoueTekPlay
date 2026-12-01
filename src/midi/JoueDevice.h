#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_events/juce_events.h>

#include <atomic>
#include <optional>

/** Owns the MIDI connection to the Joué Play.

    - Automatic mode: connects to the first Joué Play found, at startup and whenever
      the MIDI device list changes (hot-plug).
    - Manual mode: connects to a user-selected MIDI input (fallback for other
      controllers), and reconnects to it when it is plugged back in.
    - When the main port is a Joué board, its "Joue Edit" port is opened too.

    All public methods must be called on the message thread. Incoming MIDI is forwarded
    to the Receiver on the MIDI thread.
*/
class JoueDevice final : private juce::MidiInputCallback,
                         private juce::Timer
{
public:
    /** The board exposes two MIDI ports: "Joue Play" (notes, CC, pitch bend) and
        "Joue Edit" (SysEx, e.g. pad notifications).
    */
    enum class Port { main, edit };

    /** Receives incoming MIDI. Called on the MIDI thread: must not block. */
    struct Receiver
    {
        virtual ~Receiver() = default;
        virtual void handleMidi (Port, const juce::MidiMessage&) = 0;
    };

    /** Notified on the message thread when the connection or the device list changes. */
    struct Listener
    {
        virtual ~Listener() = default;
        virtual void joueDeviceChanged() = 0;
    };

    enum class Mode { automatic, manual };

    struct Status
    {
        bool connected = false;
        bool isJoue = false;      // a Joué instrument (vs. another MIDI controller)
        bool hasOutput = false;
        bool hasEditPort = false;
        juce::MidiDeviceInfo input;
    };

    /** The receiver, if any, must outlive this object. */
    explicit JoueDevice (Receiver* receiver = nullptr);
    ~JoueDevice() override;

    /** Starts watching the device list and connects. */
    void start();

    void selectAutomatic();
    void selectManual (const juce::MidiDeviceInfo& input);

    Mode getMode() const noexcept { return mode; }
    const juce::MidiDeviceInfo& getManualSelection() const noexcept { return manualSelection; }
    const Status& getStatus() const noexcept { return status; }
    const juce::Array<juce::MidiDeviceInfo>& getAvailableInputs() const noexcept { return availableInputs; }

    /** Sends a message to the connected device (e.g. SysEx requests). */
    bool sendMessage (const juce::MidiMessage&);

    /** Activity counters, safe to read from any thread. */
    uint32_t getReceivedMessageCount() const noexcept { return receivedCount.load (std::memory_order_relaxed); }
    uint32_t getLastShortMessage() const noexcept     { return lastShortMessage.load (std::memory_order_relaxed); }

    void addListener (Listener* l)    { listeners.add (l); }
    void removeListener (Listener* l) { listeners.remove (l); }

private:
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;
    void timerCallback() override;

    void refresh();
    std::optional<juce::MidiDeviceInfo> findTarget() const;
    void open (const juce::MidiDeviceInfo& input);
    void openEditPortIfNeeded();
    void close();
    void notify();

    Receiver* const receiver;

    Mode mode = Mode::automatic;
    juce::MidiDeviceInfo manualSelection;

    juce::Array<juce::MidiDeviceInfo> availableInputs;
    std::unique_ptr<juce::MidiInput> midiInput;
    std::unique_ptr<juce::MidiInput> editInput;
    std::atomic<juce::MidiInput*> editInputForCallback { nullptr };   // read on the MIDI thread
    std::unique_ptr<juce::MidiOutput> midiOutput;
    Status status;

    juce::MidiDeviceListConnection deviceListConnection;
    juce::ListenerList<Listener> listeners;

    std::atomic<uint32_t> receivedCount { 0 };
    std::atomic<uint32_t> lastShortMessage { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (JoueDevice)
};
