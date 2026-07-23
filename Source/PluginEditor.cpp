#include "PluginEditor.h"
#include "dsp/ModulationEngine.h"

namespace
{
    const char* knobParam[4] = { SpatialPannerProcessor::ParamID::azimuth,
                                 SpatialPannerProcessor::ParamID::elevation,
                                 SpatialPannerProcessor::ParamID::distance,
                                 SpatialPannerProcessor::ParamID::outputGain };
    const char* knobName[4]  = { "Azimuth", "Elevation", "Distance", "Output" };
    const char* amtSuffix[3] = { " deg", " deg", " m" };
}

//==============================================================================
SpatialPannerEditor::SpatialPannerEditor (SpatialPannerProcessor& p)
    : AudioProcessorEditor (&p), processor (p), scene (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (scene);

    auto smallLabel = [] (juce::Label& l, const juce::String& t, juce::Justification j)
    {
        l.setText (t, juce::dontSendNotification);
        l.setJustificationType (j);
        l.setFont (juce::FontOptions (10.0f));
        l.setColour (juce::Label::textColourId, Palette::text2);
    };

    for (int i = 0; i < 4; ++i)
    {
        knobs[i].setShowsMod (i < 3);
        addAndMakeVisible (knobs[i]);
        knobAtt[i] = std::make_unique<SA> (processor.apvts, knobParam[i], knobs[i]);

        smallLabel (knobLabels[i], knobName[i], juce::Justification::centred);
        knobLabels[i].setColour (juce::Label::textColourId, Palette::text1);
        addAndMakeVisible (knobLabels[i]);

        knobValues[i].setJustificationType (juce::Justification::centred);
        knobValues[i].setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::plain));
        knobValues[i].setColour (juce::Label::textColourId, Palette::text0);
        addAndMakeVisible (knobValues[i]);
    }

    // LFO rows
    juce::StringArray divisions;
    for (int d = 0; d < ModulationEngine::numDivisions(); ++d)
        divisions.add (ModulationEngine::divisionName (d));

    for (int i = 0; i < 3; ++i)
    {
        amount[i].setSliderStyle (juce::Slider::LinearBar);
        amount[i].setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        amount[i].setTextValueSuffix (amtSuffix[i]);
        addAndMakeVisible (amount[i]);
        amtAtt[i] = std::make_unique<SA> (processor.apvts, SpatialPannerProcessor::ParamID::lfoAmount[i], amount[i]);
        smallLabel (amountLabel[i], "Amount", juce::Justification::centredRight);
        addAndMakeVisible (amountLabel[i]);

        rate[i].setSliderStyle (juce::Slider::LinearBar);
        rate[i].setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        rate[i].setTextValueSuffix (" Hz");
        addAndMakeVisible (rate[i]);
        rateAtt[i] = std::make_unique<SA> (processor.apvts, SpatialPannerProcessor::ParamID::lfoRateHz[i], rate[i]);
        smallLabel (rateLabel[i], "Rate", juce::Justification::centredRight);
        addAndMakeVisible (rateLabel[i]);

        for (int d = 0; d < divisions.size(); ++d)
            division[i].addItem (divisions[d], d + 1);
        division[i].setJustificationType (juce::Justification::centredLeft);
        addChildComponent (division[i]);   // visibility toggled by sync
        divAtt[i] = std::make_unique<CA> (processor.apvts, SpatialPannerProcessor::ParamID::lfoDiv[i], division[i]);
    }

    polarity = std::make_unique<SegSwitch> (*processor.apvts.getParameter (SpatialPannerProcessor::ParamID::lfoBipolar), "UNI", "BI");
    sync     = std::make_unique<SegSwitch> (*processor.apvts.getParameter (SpatialPannerProcessor::ParamID::lfoSync),    "FREE", "SYNC");
    addAndMakeVisible (*polarity);
    addAndMakeVisible (*sync);
    smallLabel (polarityLabel, "Polarity", juce::Justification::centredRight);
    smallLabel (clockLabel,    "Clock",    juce::Justification::centredRight);
    addAndMakeVisible (polarityLabel);
    addAndMakeVisible (clockLabel);

    setSize (800, 470);
    startTimerHz (30);
}

SpatialPannerEditor::~SpatialPannerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void SpatialPannerEditor::timerCallback()
{
    for (int i = 0; i < 4; ++i)
        if (auto* prm = processor.apvts.getParameter (knobParam[i]))
            knobValues[i].setText (prm->getCurrentValueAsText() + " " + prm->getLabel(), juce::dontSendNotification);

    knobs[0].setModProportion ((float) knobs[0].valueToProportionOfLength (processor.viz.az.load()));
    knobs[1].setModProportion ((float) knobs[1].valueToProportionOfLength (processor.viz.el.load()));
    knobs[2].setModProportion ((float) knobs[2].valueToProportionOfLength (processor.viz.dist.load()));

    const bool synced = processor.apvts.getRawParameterValue (SpatialPannerProcessor::ParamID::lfoSync)->load() > 0.5f;
    for (int i = 0; i < 3; ++i)
    {
        rate[i].setVisible (! synced);
        division[i].setVisible (synced);
    }
}

//==============================================================================
void SpatialPannerEditor::paint (juce::Graphics& g)
{
    g.fillAll (Palette::bg1);

    auto title = getLocalBounds().removeFromTop (40);
    g.setColour (Palette::line);
    g.fillRect (title.removeFromBottom (1));
    g.setColour (Palette::accent);
    g.fillEllipse (18.0f, 16.0f, 8.0f, 8.0f);
    g.setColour (Palette::text0);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("SPATIAL PANNER", 34, 0, 260, 40, juce::Justification::centredLeft);
    g.setColour (Palette::text2);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::plain));
    g.drawText ("BINAURAL · HRIR · LISTEN S001", getLocalBounds().removeFromTop (40).removeFromRight (260).reduced (10, 0),
                juce::Justification::centredRight);
}

void SpatialPannerEditor::resized()
{
    auto b = getLocalBounds();
    b.removeFromTop (40);   // title bar

    scene.setBounds (b.removeFromLeft (juce::roundToInt (b.getWidth() * 0.58f)));

    auto rack = b.reduced (16, 12);
    const int rowH = rack.getHeight() / 4;

    for (int i = 0; i < 4; ++i)
    {
        auto row = rack.removeFromTop (rowH).reduced (0, 4);
        auto knobCol = row.removeFromLeft (86);

        auto kb = knobCol.removeFromTop (58);
        knobs[i].setBounds (kb.withSizeKeepingCentre (58, 58));
        knobLabels[i].setBounds (knobCol.removeFromTop (14));
        knobValues[i].setBounds (knobCol.removeFromTop (14));

        auto cell = row.reduced (12, 0);
        if (i < 3)
        {
            auto top = cell.removeFromTop (cell.getHeight() / 2).reduced (0, 3);
            auto bot = cell.reduced (0, 3);
            const int lblW = 52;
            amountLabel[i].setBounds (top.removeFromLeft (lblW));
            amount[i].setBounds (top.reduced (6, 4));
            rateLabel[i].setBounds (bot.removeFromLeft (lblW));
            auto ctl = bot.reduced (6, 4);
            rate[i].setBounds (ctl);
            division[i].setBounds (ctl);
        }
        else
        {
            auto top = cell.removeFromTop (cell.getHeight() / 2).reduced (0, 3);
            auto bot = cell.reduced (0, 3);
            const int lblW = 52;
            polarityLabel.setBounds (top.removeFromLeft (lblW));
            polarity->setBounds (top.removeFromLeft (110).reduced (0, 3));
            clockLabel.setBounds (bot.removeFromLeft (lblW));
            sync->setBounds (bot.removeFromLeft (110).reduced (0, 3));
        }
    }
}
