#include "Ui.h"

class RiffStudioApp : public JUCEApplication
{
public:
    const String getApplicationName() override { return "RiffStudio"; }
    const String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override { return false; }

    void initialise (const String& cmd) override
    {
        // 테스트용: RiffStudio --render 파일.wav → 기본 곡을 렌더링하고 종료
        if (cmd.contains ("--render"))
        {
            auto args = StringArray::fromTokens (cmd.fromFirstOccurrenceOf ("--render", false, false), true);
            args.removeEmptyStrings();
            const File f = File::getCurrentWorkingDirectory().getChildFile (args.isEmpty() ? "render.wav" : args[0].unquoted());
            const int guitarPreset = args.size() > 1 ? args[1].getIntValue() : 3;
            for (int t = 0; t < MaxTracks; ++t) applyPreset (project.tracks[(size_t) t].fx, t == 0 ? 7 : t == 1 ? 6 : guitarPreset);
            {
                // 오디오 트랙에 사인파 클립 하나 넣어 이펙터 체인까지 통과시킴
                auto buf = std::make_shared<AudioBuffer<float>> (1, 48000 * 4);
                for (int i = 0; i < buf->getNumSamples(); ++i) buf->setSample (0, i, 0.3f * std::sin (2.0f * MathConstants<float>::pi * 110.0f * (float) i / 48000.0f) * std::exp (-(float) (i % 24000) / 12000.0f));
                Clip c; c.buf = buf; c.start = 48000; c.computePeaks();
                project.tracks[2].clips->push_back (c);
            }
            writeWav (f, renderMixdown (project, 48000.0), 48000.0, 24);
            quit();
            return;
        }
        LookAndFeel::setDefaultLookAndFeel (&lf);

        PropertiesFile::Options o;
        o.applicationName = "RiffStudio"; o.folderName = "RiffStudio"; o.filenameSuffix = ".settings"; o.osxLibrarySubFolder = "Application Support";
        props.setStorageParameters (o);

        // 오디오 장치: 저장된 설정 → 없으면 ASIO 우선
        auto saved = props.getUserSettings()->getXmlValue ("audio");
        dm.initialise (8, 2, saved.get(), true);
        if (saved == nullptr)
            for (auto* type : dm.getAvailableDeviceTypes())
                if (type->getTypeName() == "ASIO")
                {
                    type->scanForDevices();
                    if (type->getDeviceNames (true).size() > 0) dm.setCurrentAudioDeviceType ("ASIO", true);
                    break;
                }

        for (auto& m : MidiInput::getAvailableDevices()) dm.setMidiInputDeviceEnabled (m.identifier, true);
        dm.addMidiInputDeviceCallback ({}, &engine);
        dm.addAudioCallback (&engine);

        window = std::make_unique<MainWindow> (dm, project, engine, *props.getUserSettings());
    }

    void shutdown() override
    {
        if (window == nullptr) return;
        if (auto xml = dm.createStateXml()) props.getUserSettings()->setValue ("audio", xml.get());
        else if (auto* d = dm.getCurrentAudioDevice()) { juce::ignoreUnused (d); }
        props.saveIfNeeded();
        dm.removeAudioCallback (&engine);
        dm.removeMidiInputDeviceCallback ({}, &engine);
        window = nullptr;
        LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

    void systemRequestedQuit() override
    {
        if (window != nullptr)
            if (auto* mc = dynamic_cast<MainComponent*> (window->getContentComponent())) { mc->requestQuit(); return; }
        quit();
    }

    class MainWindow : public DocumentWindow
    {
    public:
        MainWindow (AudioDeviceManager& dm, Project& p, Engine& e, PropertiesFile& st)
            : DocumentWindow ("RiffStudio", Col::bg, DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent (dm, p, e, st), true);
            setResizable (true, true);
            setResizeLimits (1000, 700, 10000, 10000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }
        void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

private:
    DarkLF lf;
    ApplicationProperties props;
    AudioDeviceManager dm;
    Project project;
    Engine engine { project };
    std::unique_ptr<MainWindow> window;
};

START_JUCE_APPLICATION (RiffStudioApp)
