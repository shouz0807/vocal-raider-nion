#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

class VocalRiderAudioProcessor : public juce::AudioProcessor,
                                 private juce::Timer
{
public:
    VocalRiderAudioProcessor();
    ~VocalRiderAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Vocal Rider"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // Valores que lee la interfaz (escritos desde el hilo de audio)
    std::atomic<float> inputLevelDb  { -100.0f };   // nivel de la voz (dBFS, RMS 100 ms)
    std::atomic<float> outputLevelDb { -100.0f };   // nivel tras el rider
    std::atomic<float> riderDb       { 0.0f };      // ganancia actual del rider
    std::atomic<bool>  ridingActive  { false };     // true = LED "Ride", false = LED "Idle"

private:
    void timerCallback() override;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    double fs = 44100.0;
    float vocalMs = 0.0f, outMs = 0.0f, gainDb = 0.0f;
    int holdLeft = 0;
    juce::SmoothedValue<float> outGain { 1.0f };

    std::atomic<bool> liveRiding { false };   // el rider calcula la ganancia (no es manual ni Read)
    bool gestureOpen = false;                 // gesto de escritura de automatización abierto

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalRiderAudioProcessor)
};
