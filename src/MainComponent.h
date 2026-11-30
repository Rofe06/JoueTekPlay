#pragma once

#include <JuceHeader.h>

#include "midi/JoueDevice.h"

class MainComponent final : public juce::Component,
                            private juce::ChangeListener,
                            private JoueDevice::Listener,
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
    void timerCallback() override;

    void updateAudioStatus();
    void updateMidiStatus();
    void rebuildDeviceSelector();
    void deviceSelectorChanged();

    juce::AudioDeviceManager deviceManager;
    JoueDevice joueDevice;

    juce::Rectangle<int> ledBounds;
    juce::Label midiStatusLabel;
    juce::ComboBox deviceSelector;
    juce::Label activityLabel;
    juce::Label audioStatusLabel;

    uint32_t lastSeenMessageCount = 0;
    juce::uint32 lastActivityTime = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
