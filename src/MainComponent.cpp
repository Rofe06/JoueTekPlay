#include "MainComponent.h"

namespace
{
constexpr int numInputChannels  = 0;
constexpr int numOutputChannels = 2;

constexpr int autoItemId = 1;
constexpr int firstDeviceItemId = 2;

constexpr int activityFlashMs = 150;

juce::String describeShortMessage (uint32_t packed)
{
    const auto status = static_cast<juce::uint8> (packed >> 16);
    const auto data1  = static_cast<juce::uint8> (packed >> 8);
    const auto data2  = static_cast<juce::uint8> (packed);

    return juce::MidiMessage (status, data1, data2).getDescription();
}
} // namespace

MainComponent::MainComponent()
{
    const auto error = deviceManager.initialiseWithDefaultDevices (numInputChannels, numOutputChannels);

    if (error.isNotEmpty())
    {
        DBG ("AudioDeviceManager initialisation error: " << error);
    }

    deviceManager.addChangeListener (this);

    midiStatusLabel.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    addAndMakeVisible (midiStatusLabel);

    deviceSelector.onChange = [this] { deviceSelectorChanged(); };
    addAndMakeVisible (deviceSelector);

    activityLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (activityLabel);

    audioStatusLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (audioStatusLabel);

    joueDevice.addListener (this);
    joueDevice.start();

    updateAudioStatus();
    updateMidiStatus();
    rebuildDeviceSelector();

    startTimerHz (30);
    setSize (800, 600);
}

MainComponent::~MainComponent()
{
    stopTimer();
    joueDevice.removeListener (this);
    deviceManager.removeChangeListener (this);
    deviceManager.closeAudioDevice();
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));

    const auto& status = joueDevice.getStatus();
    const auto colour = ! status.connected ? juce::Colours::red
                      : status.isJoue      ? juce::Colours::limegreen
                                           : juce::Colours::orange;

    const auto led = ledBounds.toFloat();
    g.setColour (colour);
    g.fillEllipse (led);
    g.setColour (colour.darker());
    g.drawEllipse (led, 1.5f);

    g.setColour (juce::Colours::grey);
    g.drawHorizontalLine (64, 0.0f, (float) getWidth());
}

void MainComponent::resized()
{
    auto area = getLocalBounds().reduced (12);

    auto header = area.removeFromTop (40);
    ledBounds = header.removeFromLeft (16).withSizeKeepingCentre (16, 16);
    header.removeFromLeft (8);
    deviceSelector.setBounds (header.removeFromRight (260).reduced (0, 6));
    midiStatusLabel.setBounds (header);

    area.removeFromTop (16);
    activityLabel.setBounds (area.removeFromTop (24));
    audioStatusLabel.setBounds (area);
}

void MainComponent::changeListenerCallback (juce::ChangeBroadcaster*)
{
    updateAudioStatus();
}

void MainComponent::joueDeviceChanged()
{
    updateMidiStatus();
    rebuildDeviceSelector();
}

void MainComponent::timerCallback()
{
    const auto count = joueDevice.getReceivedMessageCount();
    const auto now = juce::Time::getMillisecondCounter();

    if (count != lastSeenMessageCount)
    {
        lastSeenMessageCount = count;
        lastActivityTime = now;
        activityLabel.setText ("MIDI in: " + juce::String (count) + " messages  |  last: "
                                   + describeShortMessage (joueDevice.getLastShortMessage()),
                               juce::dontSendNotification);
    }

    const auto active = now - lastActivityTime < activityFlashMs;
    activityLabel.setColour (juce::Label::textColourId, active ? juce::Colours::limegreen
                                                               : juce::Colours::lightgrey);
}

void MainComponent::updateAudioStatus()
{
    juce::String text;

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

    audioStatusLabel.setText (text, juce::dontSendNotification);
}

void MainComponent::updateMidiStatus()
{
    const auto& status = joueDevice.getStatus();
    juce::String text;

    if (status.connected)
        text << "Connected: " << status.input.name << (status.hasOutput ? "" : " (input only)");
    else if (joueDevice.getMode() == JoueDevice::Mode::automatic)
        text << "No Joue Play detected - plug it in via USB";
    else
        text << "Disconnected: " << joueDevice.getManualSelection().name;

    midiStatusLabel.setText (text, juce::dontSendNotification);

    // Reset the activity line on every (re)connection; timerCallback() fills it as messages arrive.
    lastSeenMessageCount = joueDevice.getReceivedMessageCount();
    activityLabel.setText (status.connected ? "MIDI in: waiting for messages (touch the pad)" : "MIDI in: -",
                           juce::dontSendNotification);

    repaint();
}

void MainComponent::rebuildDeviceSelector()
{
    deviceSelector.clear (juce::dontSendNotification);
    deviceSelector.addItem ("Auto (Joue Play)", autoItemId);

    const auto& inputs = joueDevice.getAvailableInputs();

    if (! inputs.isEmpty())
        deviceSelector.addSeparator();

    for (int i = 0; i < inputs.size(); ++i)
        deviceSelector.addItem (inputs[i].name, firstDeviceItemId + i);

    if (joueDevice.getMode() == JoueDevice::Mode::automatic)
    {
        deviceSelector.setSelectedId (autoItemId, juce::dontSendNotification);
        return;
    }

    const auto& wanted = joueDevice.getManualSelection();

    for (int i = 0; i < inputs.size(); ++i)
    {
        if (inputs[i].identifier == wanted.identifier || inputs[i].name == wanted.name)
        {
            deviceSelector.setSelectedId (firstDeviceItemId + i, juce::dontSendNotification);
            return;
        }
    }

    // Manually selected device is unplugged: show it as such until it comes back.
    deviceSelector.setText (wanted.name + " (unplugged)", juce::dontSendNotification);
}

void MainComponent::deviceSelectorChanged()
{
    const auto id = deviceSelector.getSelectedId();

    if (id == autoItemId)
    {
        joueDevice.selectAutomatic();
        return;
    }

    const auto index = id - firstDeviceItemId;
    const auto& inputs = joueDevice.getAvailableInputs();

    if (juce::isPositiveAndBelow (index, inputs.size()))
        joueDevice.selectManual (inputs[index]);
}
