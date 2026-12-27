#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace vr
{
    // Coordenadas de la interfaz (340 x 599 px, igual que el prototipo web)
    inline float yv (float db) { return 320.0f - db * 9.25f; }   // 0 dB en y=320, ±12 dB = ±111 px
    inline constexpr int W = 340, H = 599;                       // tamaño base de la interfaz
}

// Fader / knob / marcador dibujado a mano y enlazado a un parámetro (con gestos para el host)
class VRControl : public juce::Component
{
public:
    enum Kind { Rider, Output, Range, Target, Knob };

    VRControl (juce::RangedAudioParameter& p, Kind k, juce::Rectangle<int> boundsInEditor,
               std::function<float()> display = {}, std::function<void()> onGrab = {});

    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    float shown() const { return shownFn ? shownFn() : value; }
    juce::Rectangle<float> handle (bool top = true) const;
    void paintKnob (juce::Graphics&);

    Kind kind;
    juce::RangedAudioParameter& param;
    std::function<float()> shownFn;
    std::function<void()> grabFn;
    float value = 0.0f, startNorm = 0.0f;
    bool topHandle = true, gestureOn = false;
    juce::ParameterAttachment attach;
};

// Panel de tamaño fijo (340 x 599) con toda la interfaz; el editor lo escala al redimensionar la ventana
class VocalRiderPanel : public juce::Component,
                        private juce::Timer
{
public:
    explicit VocalRiderPanel (VocalRiderAudioProcessor&);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override { repaint(); }
    void paintStatic (juce::Graphics&);
    void setParam (const juce::String& id, float plainValue);
    float getParam (const juce::String& id) const;

    VocalRiderAudioProcessor& proc;
    juce::Image background;
    float bgScale = 0.0f;
    std::unique_ptr<VRControl> rider, output, range, target, spill, vocal, music;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalRiderPanel)
};

class VocalRiderEditor : public juce::AudioProcessorEditor
{
public:
    explicit VocalRiderEditor (VocalRiderAudioProcessor&);
    void resized() override;

private:
    VocalRiderPanel panel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalRiderEditor)
};
