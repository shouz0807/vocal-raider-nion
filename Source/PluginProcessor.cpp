#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

VocalRiderAudioProcessor::VocalRiderAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",     AudioChannelSet::stereo(), true)
                          .withInput  ("Sidechain", AudioChannelSet::stereo(), false)   // música (opcional)
                          .withOutput ("Output",    AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    startTimerHz (30);
}

VocalRiderAudioProcessor::~VocalRiderAudioProcessor()
{
    stopTimer();
    if (gestureOpen)
        apvts.getParameter ("rider")->endChangeGesture();
}

AudioProcessorValueTreeState::ParameterLayout VocalRiderAudioProcessor::createLayout()
{
    using NR = NormalisableRange<float>;
    const auto db = AudioParameterFloatAttributes().withLabel ("dB");
    AudioProcessorValueTreeState::ParameterLayout l;

    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "target", 1 }, "Target", NR (-40.0f, -6.0f, 0.1f), -18.0f, db));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "range",  1 }, "Range",  NR (0.0f, 24.0f, 0.1f),   12.0f, db));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "rider",  1 }, "Rider",  NR (-12.0f, 12.0f, 0.1f),  0.0f, db));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output", NR (-12.0f, 12.0f, 0.1f),  0.0f, db));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "vocal",  1 }, "Vocal sensitivity", NR (-10.0f, 10.0f, 0.1f), 0.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "music",  1 }, "Music sensitivity", NR (-10.0f, 10.0f, 0.1f), 0.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "spill",  1 }, "Spill",  NR (-10.0f, 10.0f, 0.1f),  0.0f));
    l.add (std::make_unique<AudioParameterBool>  (ParameterID { "slow",   1 }, "Slow",   false));
    l.add (std::make_unique<AudioParameterBool>  (ParameterID { "ride",   1 }, "Ride",   true));
    l.add (std::make_unique<AudioParameterChoice>(ParameterID { "auto",   1 }, "Automation", StringArray { "Off", "Write", "Read" }, 0));
    return l;
}

bool VocalRiderAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();

    if (in != out || (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()))
        return false;

    const auto sc = layouts.getChannelSet (true, 1);
    return sc.isDisabled() || sc == AudioChannelSet::mono() || sc == AudioChannelSet::stereo();
}

void VocalRiderAudioProcessor::prepareToPlay (double sampleRate, int)
{
    fs = sampleRate;
    outGain.reset (sampleRate, 0.02);
    outGain.setCurrentAndTargetValue (1.0f);
    vocalMs = outMs = gainDb = 0.0f;
    holdLeft = 0;
}

void VocalRiderAudioProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

    auto main = getBusBuffer (buffer, false, 0);
    const int numCh = main.getNumChannels();
    const int n     = main.getNumSamples();
    if (n == 0 || numCh == 0)
        return;

    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    const float target = get ("target"), range = get ("range"), manual = get ("rider"), outDb = get ("output");
    const float vocalSens = get ("vocal"), musicSens = get ("music"), spill = get ("spill");
    const bool  slow = get ("slow") > 0.5f, rideOn = get ("ride") > 0.5f;
    const int   autoMode = (int) get ("auto");                  // 0 Off, 1 Write, 2 Read
    const bool  live = rideOn && autoMode != 2;                 // el rider calcula la ganancia

    // 1) Nivel de la voz (RMS con ventana ~100 ms), medido antes de aplicar ganancia
    float blockMs = 0.0f;
    for (int c = 0; c < numCh; ++c)
    {
        const float r = main.getRMSLevel (c, 0, n);
        blockMs += r * r;
    }
    blockMs /= (float) numCh;
    vocalMs += (1.0f - std::exp (-(float) n / (0.1f * (float) fs))) * (blockMs - vocalMs);
    const float vocalDb = 10.0f * std::log10 (vocalMs + 1.0e-10f);

    // 2) Nivel de la música (sidechain opcional)
    float musicDb = -100.0f;
    const bool hasSc = getBusCount (true) > 1 && getBus (true, 1) != nullptr && getBus (true, 1)->isEnabled();
    if (hasSc)
    {
        auto scBuf = getBusBuffer (buffer, true, 1);
        float r = 0.0f;
        for (int c = 0; c < scBuf.getNumChannels(); ++c)
            r = jmax (r, scBuf.getRMSLevel (c, 0, n));
        musicDb = Decibels::gainToDecibels (r, -100.0f);
    }

    // 3) Decisión de ganancia
    float desired, coef;
    bool riding = false;

    if (live)
    {
        const float threshold = -50.0f - vocalSens * 2.0f;                         // Vocal: más sensible = umbral más bajo
        const float musicLimit = 12.0f - (musicSens + 10.0f) * 0.6f;               // Music: cuánto puede dominar la música
        const bool  musicDominant = hasSc && (musicDb - vocalDb) > musicLimit;
        const int   holdMax = (int) (fs * (0.05 + (spill + 10.0f) / 20.0f * 0.45)); // Spill: 50–500 ms de retención

        if (vocalDb > threshold && ! musicDominant)
            holdLeft = holdMax;
        else
            holdLeft = jmax (0, holdLeft - n);

        riding  = holdLeft > 0;
        desired = riding ? jlimit (-range * 0.5f, range * 0.5f, target - vocalDb) : gainDb;   // sin voz: mantiene la ganancia
        coef    = 1.0f - std::exp (-1.0f / ((slow ? 0.8f : 0.2f) * (float) fs));
    }
    else
    {
        desired = manual;                                                           // Idle manual o Read (automatización del host)
        coef    = 1.0f - std::exp (-1.0f / (0.02f * (float) fs));
    }

    // 4) Aplicar ganancia (rider + output), suavizada muestra a muestra
    outGain.setTargetValue (Decibels::decibelsToGain (outDb));
    for (int i = 0; i < n; ++i)
    {
        gainDb += coef * (desired - gainDb);
        const float g = Decibels::decibelsToGain (gainDb) * outGain.getNextValue();
        for (int c = 0; c < numCh; ++c)
            main.getWritePointer (c)[i] *= g;
    }

    // 5) Medidores para la interfaz
    float outBlock = 0.0f;
    for (int c = 0; c < numCh; ++c)
    {
        const float r = main.getRMSLevel (c, 0, n);
        outBlock += r * r;
    }
    outBlock /= (float) numCh;
    outMs += (1.0f - std::exp (-(float) n / (0.1f * (float) fs))) * (outBlock - outMs);

    inputLevelDb.store (vocalDb);
    outputLevelDb.store (10.0f * std::log10 (outMs + 1.0e-10f));
    riderDb.store (live ? gainDb : manual);
    ridingActive.store (live && riding);
    liveRiding.store (live);
}

// Hilo de mensajes: en modo Write envía la ganancia calculada al host como automatización.
void VocalRiderAudioProcessor::timerCallback()
{
    auto* p = apvts.getParameter ("rider");
    const bool write = liveRiding.load() && (int) apvts.getRawParameterValue ("auto")->load() == 1;

    if (write)
    {
        if (! gestureOpen) { p->beginChangeGesture(); gestureOpen = true; }
        p->setValueNotifyingHost (p->convertTo0to1 (riderDb.load()));
    }
    else if (gestureOpen)
    {
        p->endChangeGesture();
        gestureOpen = false;
    }
}

void VocalRiderAudioProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void VocalRiderAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* VocalRiderAudioProcessor::createEditor() { return new VocalRiderEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VocalRiderAudioProcessor(); }
