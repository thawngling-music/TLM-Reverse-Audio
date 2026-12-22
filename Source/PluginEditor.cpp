#include "PluginEditor.h"
#include "engine/Exporter.h"

MainView::MainView (TLMProcessor& p) : processor (p)
{
    for (auto* c : std::initializer_list<juce::Component*> { &original, &reversed, &playA, &playB, &flip,
             &audioTab, &midiTab, &fade, &loop, &normalize, &trim, &drag, &exportButton,
             &captureButton, &lengthButton, &stopButton, &speed, &mix })
        addAndMakeVisible (c);

    original.setBounds (16, 58, 428, 296);
    flip.setBounds (452, 160, 56, 56);
    reversed.setBounds (516, 58, 428, 296);
    playA.setBounds (400, 66, 34, 34);
    playB.setBounds (900, 66, 34, 34);
    audioTab.setBounds (808, 15, 68, 28);
    midiTab.setBounds (876, 15, 68, 28);
    fade.setBounds (60, 370, 210, 34);
    loop.setBounds (286, 372, 70, 30);
    normalize.setBounds (364, 372, 100, 30);
    trim.setBounds (472, 372, 70, 30);
    drag.setBounds (660, 370, 150, 34);
    exportButton.setBounds (820, 370, 124, 34);
    captureButton.setBounds (150, 426, 130, 34);
    lengthButton.setBounds (288, 426, 70, 34);
    speed.setBounds (432, 426, 196, 34);
    mix.setBounds (706, 426, 150, 34);
    stopButton.setBounds (872, 426, 72, 34);
    captureButton.getProperties().set ("blue", true);
    captureButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    exportButton.getProperties().set ("blue", true);
    exportButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);

    fade.setSliderStyle (juce::Slider::LinearHorizontal);
    fade.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 22);
    fade.setRange (0.0, 50.0, 0.5);
    fade.setTextValueSuffix (" ms");
    fade.onDragEnd = [this] { applySettings(); };
    fade.onValueChange = [this] { if (! fade.isMouseButtonDown (true)) applySettings(); };

    for (auto* t : { &loop, &normalize, &trim })
        t->setClickingTogglesState (true);
    loop.onClick = [this] { processor.loop = loop.getToggleState(); };
    normalize.onClick = [this] { applySettings(); };
    trim.onClick = [this] { applySettings(); };

    audioTab.onClick = [this] { processor.togglePlay (0); processor.mode = TLMProcessor::audio; refresh(); };
    midiTab.onClick  = [this] { processor.togglePlay (0); processor.mode = TLMProcessor::midi;  refresh(); };
    playA.onClick = [this] { processor.togglePlay (1); };
    playB.onClick = [this] { processor.togglePlay (2); };
    // The reversed copy is made on load; the arrow (re)plays it
    flip.onClick = [this] { processor.seek (2, 0.0); };
    original.onSeek = [this] (double x) { processor.seek (1, x); };
    reversed.onSeek = [this] (double x) { processor.seek (2, x); };
    speed.setSliderStyle (juce::Slider::LinearHorizontal);
    speed.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 22);
    speed.setRange (0.25, 2.0, 0.05);
    speed.setValue (1.0, juce::dontSendNotification);
    speed.setTextValueSuffix (" x");
    speed.onDragEnd = [this] { processor.setLiveSpeed ((float) speed.getValue()); };
    speed.onValueChange = [this] { if (! speed.isMouseButtonDown (true))
                                       processor.setLiveSpeed ((float) speed.getValue()); };
    mix.setSliderStyle (juce::Slider::LinearHorizontal);
    mix.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 22);
    mix.setRange (0.0, 100.0, 1.0);
    mix.setValue (100.0, juce::dontSendNotification);
    mix.setTextValueSuffix (" %");
    mix.onValueChange = [this] { processor.liveMix = (float) mix.getValue() / 100.0f; };
    captureButton.onClick = [this] { processor.startCapture (captureSeconds); };
    stopButton.onClick = [this] { processor.stopLive(); };
    lengthButton.onClick = [this]
    {
        const double options[] = { 0.5, 1.0, 2.0, 4.0, 8.0 };
        int i = 0;
        while (i < 4 && options[i] <= captureSeconds) ++i;
        captureSeconds = options[i];
        lengthButton.setButtonText (juce::String (captureSeconds, 1) + " s");
    };
    original.onBrowse = [this] { browse(); };
    drag.getFile = [this] { return doc != nullptr ? Exporter::keepCopy (doc->output) : juce::File(); };
    exportButton.onClick = [this] { exportFile(); };

    processor.addChangeListener (this);
    refresh();
    startTimerHz (30);
}

MainView::~MainView() { processor.removeChangeListener (this); }

void MainView::applySettings()
{
    Settings s;
    s.fadeMs = (float) fade.getValue();
    s.normalize = normalize.getToggleState();
    s.trim = trim.getToggleState();
    processor.setSettings (s);
}

void MainView::refresh()
{
    doc = processor.getDocument();
    const bool isMidi = processor.mode.load() == TLMProcessor::midi;
    const auto s = processor.getSettings();
    const bool ready = doc != nullptr;

    fade.setValue (s.fadeMs, juce::dontSendNotification);
    normalize.setToggleState (s.normalize, juce::dontSendNotification);
    trim.setToggleState (s.trim, juce::dontSendNotification);
    loop.setToggleState (processor.loop.load(), juce::dontSendNotification);
    audioTab.setToggleState (! isMidi, juce::dontSendNotification);
    midiTab.setToggleState (isMidi, juce::dontSendNotification);
    for (auto* c : std::initializer_list<juce::Component*> { &fade, &normalize, &trim })
        c->setEnabled (! isMidi);

    exportButton.setButtonText (isMidi ? "EXPORT MIDI" : "EXPORT WAV");
    const bool idle = ready && processor.pending.load() == 0;
    for (auto* c : std::initializer_list<juce::Component*> { &drag, &exportButton, &flip, &playA, &playB })
        c->setEnabled (idle);

    original.setData (ready ? doc->original : nullptr,
                      juce::String::fromUTF8 ("Drop audio / MIDI here  \xc2\xb7  Browse"));
    reversed.setData (ready ? doc->reversed : nullptr, ready ? doc->output.getFileName() : juce::String());
    repaint();
}

void MainView::timerCallback()
{
    if (processor.captureFinished())
        processor.finalizeCapture();
    captureButton.setButtonText (processor.capturing.load() ? "REC..." : "CAPTURE");
    original.setPlayhead (processor.getPlayhead (1));
    reversed.setPlayhead (processor.getPlayhead (2));
    playA.setPlaying (processor.getPlaying() == 1);
    playB.setPlaying (processor.getPlaying() == 2);
    if (processor.pending.load() > 0) repaint (0, 0, 960, 56);
}

void MainView::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient::vertical (Theme::bgTop, 0.0f, Theme::bgBottom, 486.0f));
    g.fillAll();

    g.setColour (Theme::text);
    g.setFont (juce::Font (juce::FontOptions ("Snell Roundhand", 30.0f, juce::Font::bold | juce::Font::italic)));
    g.drawText ("TLM", 18, 10, 62, 38, juce::Justification::centredLeft);
    g.setColour (Theme::accent);
    g.setFont (Theme::font (22.0f, juce::Font::bold));
    g.drawText ("REVERSE", 82, 14, 120, 30, juce::Justification::centredLeft);
    g.setColour (Theme::dim);
    g.setFont (Theme::font (11.0f));
    g.drawText (juce::String::fromUTF8 ("v" TLM_VERSION_STRING " \xc2\xb7 Mac"), 204, 20, 90, 20,
                juce::Justification::centredLeft);

    const auto error = processor.getError();
    juce::String info;
    if (error.isNotEmpty())
        info = error;
    else if (processor.pending.load() > 0)
        info = "Processing... " + juce::String (juce::roundToInt (processor.progress.load() * 100.0f)) + "%";
    else if (doc != nullptr)
    {
        info = doc->source.getFileName();
        if (processor.mode.load() == TLMProcessor::audio)
        {
            const auto& d = *doc->original;
            const int ch = d.samples.getNumChannels();
            info << " | " << d.sampleRate / 1000.0 << " kHz | " << d.bits << (d.isFloat ? "-bit float" : "-bit")
                 << " | " << (ch == 1 ? "Mono" : ch == 2 ? "Stereo" : juce::String (ch) + " ch");
        }
    }
    g.setColour (error.isNotEmpty() ? juce::Colours::orange : Theme::dim);
    g.setFont (Theme::font (12.0f));
    g.drawText (info, 300, 19, 494, 20, juce::Justification::centredRight);

    g.setColour (Theme::dim);
    g.setFont (Theme::font (11.0f, juce::Font::bold));
    g.drawText ("FADE", 16, 372, 44, 30, juce::Justification::centredLeft);
    g.drawText ("REVERSE", 440, 220, 80, 16, juce::Justification::centred);
    g.setColour (Theme::accent);
    g.drawText ("LIVE REVERSE", 16, 426, 130, 34, juce::Justification::centredLeft);
    g.setColour (Theme::dim);
    g.drawText ("SPEED", 370, 426, 60, 34, juce::Justification::centredLeft);
    g.drawText ("MIX", 664, 426, 40, 34, juce::Justification::centredLeft);
}

void MainView::browse()
{
    chooser = std::make_unique<juce::FileChooser> ("Open file", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.mid;*.midi");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              if (fc.getResult().existsAsFile()) processor.loadFile (fc.getResult());
                          });
}

void MainView::exportFile()
{
    if (doc == nullptr) return;
    const auto source = doc->output;
    chooser = std::make_unique<juce::FileChooser> ("Export",
        juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile (source.getFileName()),
        "*" + source.getFileExtension());
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
        [source] (const juce::FileChooser& fc)
        {
            const auto target = fc.getResult();
            if (target != juce::File() && ! source.copyFileTo (target.withFileExtension (source.getFileExtension())))
                juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                    .withTitle ("Export failed").withMessage ("Could not save the file there.").withButton ("OK"), nullptr);
        });
}

TLMEditor::TLMEditor (TLMProcessor& p) : AudioProcessorEditor (p), view (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (view);
    view.setSize (960, 486);
    setResizable (true, true);
    setResizeLimits (720, 365, 1920, 972);
    getConstrainer()->setFixedAspectRatio (960.0 / 486.0);
    setSize (960, 486);
}

void TLMEditor::resized()
{
    view.setTransform (juce::AffineTransform::scale ((float) getWidth() / 960.0f));
}
