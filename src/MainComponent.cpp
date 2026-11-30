#include "MainComponent.h"

namespace
{
constexpr int numInputChannels  = 0;
constexpr int numOutputChannels = 2;
} // namespace

MainComponent::MainComponent()
{
    const auto error = deviceManager.initialiseWithDefaultDevices (numInputChannels, numOutputChannels);

    if (error.isNotEmpty())
    {
        DBG ("AudioDeviceManager initialisation error: " << error);
    }

    deviceManager.addChangeListener (this);

    statusLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (statusLabel);
    updateDeviceStatus();

    setSize (800, 600);
}

MainComponent::~MainComponent()
{
    deviceManager.removeChangeListener (this);
    deviceManager.closeAudioDevice();
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
}

void MainComponent::resized()
{
    statusLabel.setBounds (getLocalBounds().reduced (20));
}

void MainComponent::changeListenerCallback (juce::ChangeBroadcaster*)
{
    updateDeviceStatus();
}

void MainComponent::updateDeviceStatus()
{
    juce::String text ("JoueTekPlay\n\n");

    if (auto* device = deviceManager.getCurrentAudioDevice())
    {
        text << "Audio device: " << device->getName()
             << " (" << device->getTypeName() << ")\n"
             << juce::String (device->getCurrentSampleRate(), 0) << " Hz, "
             << device->getCurrentBufferSizeSamples() << " samples";
    }
    else
    {
        text << "No audio output device available";
    }

    statusLabel.setText (text, juce::dontSendNotification);
}
