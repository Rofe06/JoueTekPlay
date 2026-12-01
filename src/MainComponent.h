#pragma once

#include <JuceHeader.h>

#include "midi/JoueDevice.h"
#include "midi/PadDetector.h"

class MainComponent final : public juce::Component,
                            private juce::ChangeListener,
                            private JoueDevice::Listener,
                            private PadDetector::Listener,
                            private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void joueDeviceChanged() override;
    void padChanged (const PadDetector::State&) override;
    void timerCallback() override;

    void updateAudioStatus();
    void updateMidiStatus();
    void rebuildDeviceSelector();
    void deviceSelectorChanged();
    void updatePadStatus();
    void loadDefaultInstrument (joue::PadType);
    void saveSettings();

    juce::ApplicationProperties settings;
    juce::AudioDeviceManager deviceManager;
    PadDetector padDetector;                  // must outlive joueDevice (receives its MIDI)
    JoueDevice joueDevice { &padDetector };

    juce::Rectangle<int> ledBounds;
    juce::Label midiStatusLabel;
    juce::ComboBox deviceSelector;
    juce::Label padLabel;
    juce::OwnedArray<juce::TextButton> padButtons;
    juce::ToggleButton autoDetectToggle { "Auto-detect pads" };
    juce::Label activityLabel;
    juce::Label audioStatusLabel;

    uint32_t lastSeenMessageCount = 0;
    juce::uint32 lastActivityTime = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
