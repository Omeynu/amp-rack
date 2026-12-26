// Faux Archetype pour essayer Rack sans plugin commercial : même forme d'état (appModel > subModels > reverb).
#include <juce_audio_utils/juce_audio_utils.h>
using namespace juce;

struct Faux : AudioProcessor
{
    Faux() : AudioProcessor (BusesProperties().withInput ("In", AudioChannelSet::stereo()).withOutput ("Out", AudioChannelSet::stereo())) {}
    const String getName() const override { return JucePlugin_Name; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (AudioBuffer<float>&, MidiBuffer&) override {}
    double getTailLengthSeconds() const override { return 0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool hasEditor() const override { return true; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const String getProgramName (int) override { return {}; }
    void changeProgramName (int, const String&) override {}

    void getStateInformation (MemoryBlock& m) override { copyXmlToBinary (etat, m); }

    void setStateInformation (const void* d, int n) override
    {
        if (auto x = getXmlFromBinary (d, n))
            etat = *x;
        if (auto* e = getActiveEditor())
            e->repaint();
    }

    AudioProcessorEditor* createEditor() override;
    XmlElement etat { *parseXML ("<appModel><subModels><reverb reverbMix='0.1'/><preset presetChanged='false'/></subModels></appModel>") };
};

struct Vue : AudioProcessorEditor
{
    explicit Vue (Faux& f) : AudioProcessorEditor (f), faux (f)
    {
        setResizable (true, true);
        setResizeLimits (485, 370, 1942, 1482);
        getConstrainer()->setFixedAspectRatio (971.0 / 741.0);
        setSize (971, 741);
    }
    void paint (Graphics& g) override
    {
        g.fillAll (Colour (0xff1b1b19));
        g.setColour (Colours::white);
        g.setFont (FontOptions (24.0f));
        g.drawText (faux.getName() + "  reverbMix=" + faux.etat.getChildByName ("subModels")->getChildByName ("reverb")->getStringAttribute ("reverbMix"), getLocalBounds(), Justification::centred);
    }
    Faux& faux;
};

AudioProcessorEditor* Faux::createEditor() { return new Vue (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Faux; }
