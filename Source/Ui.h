#pragma once
#include "Engine.h"

namespace Col
{
    const Colour bg { 0xff111316 }, p1 { 0xff191c21 }, p2 { 0xff22262d }, p3 { 0xff2c313a }, ink { 0xffe9ebee },
                 dim { 0xff9aa2ad }, ac { 0xff33c7b3 }, rec { 0xffff4a3d }, drum { 0xfff08a4b }, syn { 0xffb98cff },
                 line { 0xff343a44 }, warn { 0xffffcc33 };
    inline Colour forType (TrackType t) { return t == TrackType::audio ? ac : t == TrackType::drum ? drum : syn; }
}

//==============================================================================
class DarkLF : public LookAndFeel_V4
{
public:
    DarkLF()
    {
        setColourScheme ({ Col::p1, Col::bg, Col::p2, Col::line, Col::ink, Col::p3, Col::ink, Col::ac, Col::ink });
        setColour (Slider::thumbColourId, Col::ac);
        setColour (Slider::trackColourId, Col::ac.withAlpha (0.6f));
        setColour (Slider::rotarySliderFillColourId, Col::ac);
        setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour (TextButton::buttonOnColourId, Col::ac);
        setColour (TextButton::textColourOnId, Colour (0xff071613));
        setColour (TextButton::buttonColourId, Col::p3);
        setColour (ComboBox::backgroundColourId, Col::p2);
        setColour (Label::textColourId, Col::ink);
        setColour (TabbedButtonBar::tabOutlineColourId, Col::line);
        setColour (TabbedComponent::backgroundColourId, Col::p1);
       #if JUCE_WINDOWS
        setDefaultSansSerifTypefaceName ("Malgun Gothic");
       #endif
    }
};

inline void styleButton (TextButton& b, bool toggle = false)
{
    b.setWantsKeyboardFocus (false);
    b.setClickingTogglesState (toggle);
}

//==============================================================================
class Meter : public Component
{
public:
    void setLevel (float v) { if (std::abs (v - level) > 0.002f) { level = v; repaint(); } }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (Colours::black); g.fillRoundedRectangle (r, 3);
        const float db = Decibels::gainToDecibels (level, -60.0f);
        const float w = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour (db > -1 ? Col::rec : db > -9 ? Col::warn : Col::ac);
        g.fillRoundedRectangle (r.withWidth (r.getWidth() * w), 3);
    }
private:
    float level = 0;
};

class MainComponent;
bool writeWav (const File& f, const AudioBuffer<float>& b, double rate, int bits);
AudioBuffer<float> renderMixdown (Project& proj, double rate);

//==============================================================================
class TrackHeader : public Component
{
public:
    TrackHeader (MainComponent& m, int index);
    void refresh();
    void resized() override;
    void paint (Graphics& g) override;
    void mouseDown (const MouseEvent&) override;
    const int idx;
    Meter inMeter;
private:
    MainComponent& mc;
    Label name;
    TextButton mute { "M" }, solo { "S" }, arm { K ("●") }, del { "X" };
    ComboBox input;
    Slider vol, pan;
};

//==============================================================================
class Timeline : public Component
{
public:
    explicit Timeline (MainComponent& m) : mc (m) { setWantsKeyboardFocus (false); }
    static constexpr int rulerH = 24, rowH = 84;
    float pxPerBar = 140;
    void paint (Graphics&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void updateSize();
    int playheadX = 0;
private:
    double samplesPerPixel() const;
    int64 snap (int64 p, bool free) const;
    MainComponent& mc;
    int dragMode = 0; int64 dragStart0 = 0; int dragX0 = 0;
};

//==============================================================================
class FxPanel : public Component
{
public:
    explicit FxPanel (MainComponent& m) : mc (m) {}
    void rebuild (int track);
    void resized() override;
    void paint (Graphics& g) override { g.fillAll (Col::p1); }
private:
    struct Box : Component
    {
        Label title; TextButton on { "OFF" };
        OwnedArray<Slider> knobs; OwnedArray<Label> labels;
        void paint (Graphics& g) override { g.setColour (Col::p2); g.fillRoundedRectangle (getLocalBounds().toFloat(), 6); g.setColour (Col::line); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6, 1); }
        void resized() override
        {
            auto r = getLocalBounds().reduced (8);
            auto top = r.removeFromTop (26);
            on.setBounds (top.removeFromRight (52)); title.setBounds (top);
            const int n = knobs.size(); if (n == 0) return;
            const int w = r.getWidth() / n;
            for (int i = 0; i < n; ++i)
            {
                auto c = r.removeFromLeft (w);
                labels[i]->setBounds (c.removeFromBottom (18));
                knobs[i]->setBounds (c);
            }
        }
    };
    MainComponent& mc;
    int track = -1;
    Label head;
    Viewport view;
    Component content;
    ComboBox preset;
    TextButton sync { K ("딜레이 템포 맞춤") };
    OwnedArray<Box> boxes;
};

//==============================================================================
class DrumPanel : public Component
{
public:
    explicit DrumPanel (MainComponent& m);
    void resized() override;
    void paint (Graphics& g) override;
    void mouseDown (const MouseEvent&) override;
    void setPattern (int p) { cur = p; for (int i = 0; i < NumPat; ++i) patBtn[i].setToggleState (i == p, dontSendNotification); repaint(); }
    void setPlayStep (int s) { if (s != playStep) { playStep = s; repaint (gridArea()); } }
private:
    Rectangle<int> gridArea() const { return getLocalBounds().withTrimmedTop (44).reduced (10, 4); }
    MainComponent& mc;
    int cur = 0, playStep = -1;
    TextButton patBtn[NumPat], clear { K ("패턴 지우기") }, copy { K ("복사") }, paste { K ("붙여넣기") };
    Slider swing; Label swingL, hint;
    float clip[NumInst][MaxSteps] {}; bool hasClip = false;
};

//==============================================================================
class PianoRoll : public Component
{
public:
    explicit PianoRoll (MainComponent& m) : mc (m) {}
    static constexpr int lo = 24, hi = 96, rowH = 12, colW = 18, keyW = 44;
    void paint (Graphics&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void updateSize();
    int track = -1, noteLen = 2, viewX = 0, playX = -1;
private:
    MainComponent& mc;
    int dragIdx = -1, dragStep = 0;
};

class RollViewport : public Viewport
{
public:
    void visibleAreaChanged (const Rectangle<int>& r) override { if (auto* p = dynamic_cast<PianoRoll*> (getViewedComponent())) { p->viewX = r.getX(); p->repaint(); } }
};

class InstPanel : public Component
{
public:
    explicit InstPanel (MainComponent& m);
    void rebuild (int track);
    void resized() override;
    void paint (Graphics& g) override { g.fillAll (Col::p1); }
    PianoRoll roll;
private:
    MainComponent& mc;
    RollViewport vp;
    Label head;
    ComboBox wave, len;
    Slider knobs[5]; Label knobL[5];
    TextButton clear { K ("노트 모두 지우기") };
};

//==============================================================================
class TunerView : public Component
{
public:
    void set (float hz) { freq = hz; repaint(); }
    void paint (Graphics& g) override
    {
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        auto r = getLocalBounds();
        g.setColour (Col::p2); g.fillRoundedRectangle (r.toFloat(), 6);
        r.reduce (10, 8);
        g.setColour (Col::dim); g.setFont (13.0f); g.drawText (K ("튜너 (E2 A2 D3 G3 B3 E4)"), r.removeFromTop (18), Justification::left);
        auto bar = r.removeFromBottom (18);
        if (freq <= 0) { g.setColour (Col::dim); g.setFont (26.0f); g.drawText ("-", r, Justification::centred); return; }
        const double m = 69 + 12 * std::log2 (freq / 440.0);
        const int note = (int) std::lround (m); const int cents = (int) std::lround ((m - note) * 100);
        const bool ok = std::abs (cents) <= 5;
        g.setColour (ok ? Col::ac : Col::ink); g.setFont (Font (FontOptions (40.0f, Font::bold)));
        g.drawText (String (names[(note % 12 + 12) % 12]) + String (note / 12 - 1), r.removeFromLeft (r.getWidth() / 2), Justification::centred);
        g.setColour (Col::dim); g.setFont (14.0f);
        auto info = r.removeFromBottom (16);
        g.drawText (String (freq, 1) + " Hz   " + (cents > 0 ? "+" : "") + String (cents) + K (" 센트"), r, Justification::centred);
        g.setColour (ok ? Col::ac : Col::warn);
        g.drawText (ok ? K ("맞음") : cents > 0 ? K ("조금 높아요 (줄을 풀어 주세요)") : K ("조금 낮아요 (줄을 조여 주세요)"), info, Justification::centred);
        // 센트 눈금: 가운데(0)가 정확, 초록 칸은 ±5센트 (귀로 거의 구분 안 되는 범위)
        g.setColour (Colours::black); g.fillRoundedRectangle (bar.toFloat(), 9);
        const auto cx = [&] (float c) { return (float) bar.getX() + (float) bar.getWidth() * (0.5f + c / 100.0f); };
        g.setColour (Col::ac.withAlpha (0.35f)); g.fillRect (Rectangle<float>::leftTopRightBottom (cx (-5), (float) bar.getY(), cx (5), (float) bar.getBottom()));
        g.setFont (10.0f);
        for (int c = -50; c <= 50; c += 5)
        {
            g.setColour (c == 0 ? Colours::white : Col::dim.withAlpha (0.6f));
            const float h = c == 0 ? (float) bar.getHeight() : c % 25 == 0 ? 8.0f : 4.0f;
            g.fillRect (cx ((float) c) - (c == 0 ? 1.0f : 0.5f), (float) bar.getBottom() - h, c == 0 ? 2.0f : 1.0f, h);
        }
        for (int c : { -50, -25, 25, 50 })
        { g.setColour (Col::dim); g.drawText ((c > 0 ? "+" : "") + String (c), (int) cx ((float) c) - 15, bar.getY() - 14, 30, 12, Justification::centred); }
        const float x = cx ((float) jlimit (-50, 50, cents));
        g.setColour (ok ? Col::ac : Col::warn); g.fillRoundedRectangle (x - 3, (float) bar.getY() - 4, 6.0f, (float) bar.getHeight() + 8, 2.0f);
    }
private:
    float freq = 0;
};

class InputPanel : public Component
{
public:
    explicit InputPanel (MainComponent& m);
    void rebuild (int track);
    void restoreFromEngine();
    void resized() override;
    void paint (Graphics& g) override { g.fillAll (Col::p1); }
    Meter meter; TunerView tuner; Label latency, midiInfo;
private:
    MainComponent& mc;
    int track = -1;
    TextButton settings { K ("오디오 장치 설정 (ASIO)") };
    Label head, gainL, offL, help;
    ComboBox input;
    Slider gain, offset;
    ToggleButton monitor { K ("모니터링 (녹음 대기 트랙의 이펙터를 거쳐 들림)") };
};

//==============================================================================
class MainComponent : public Component, private Timer, private ChangeListener
{
public:
    MainComponent (AudioDeviceManager& dm, Project& p, Engine& e, PropertiesFile& settings);
    void requestQuit();
    bool loadProjectFile (const File& f);
    bool writeProject (const File& file);
    String projectHash() const { return JSON::toString (projectToVar(), true); }
    ~MainComponent() override;

    AudioDeviceManager& dm; Project& proj; Engine& eng; PropertiesFile& settings;
    int sel = -1;
    int selClipTrack = -1; size_t selClipIdx = 0;

    std::vector<int> rows() const { std::vector<int> r; for (int i = 0; i < MaxTracks; ++i) if (proj.tracks[(size_t) i].active) r.push_back (i); return r; }
    double sr() const { return eng.sampleRate(); }
    double samplesPerStep() const { return proj.samplesPerStep (sr()); }
    void select (int t);
    void rebuildTracks();
    void deleteTrack (int t);
    void showTab (int i) { tabs.setCurrentTabIndex (i); }
    void fillInputChoices (ComboBox& c, int track);
    void openAudioSettings();
    void refreshAll() { timeline.updateSize(); timeline.repaint(); for (auto* h : headers) h->refresh(); }
    DrumPanel* drumPanel() { return &drumP; }
    void clipsChanged (int) { timeline.repaint(); instP.roll.repaint(); }

    void paint (Graphics&) override;
    void resized() override;
    bool keyPressed (const KeyPress&) override;

private:
    void timerCallback() override;
    void changeListenerCallback (ChangeBroadcaster*) override;
    void playPressed (bool record);
    void addTrack (TrackType t);
    void exportWav();
    void saveProject (bool askFolder, std::function<void (bool)> done = {});
    void loadProject();
    var projectToVar() const;
    bool isDirty() const { return projectHash() != savedHash; }
    void updateTitle();
    void syncSigCombo();
    File projectFile;
    File lastFolder() const;
    String savedHash;
    void setBars (int n);

    TextButton home { K ("처음") }, play { K ("▶ 재생") }, stopB { K ("■ 정지") }, recB { K ("● 녹음") };
    Label lcd, bpmL, barsL, masterL;
    Slider bpm, bars, master;
    ComboBox sig;
    TextButton loop { K ("루프") }, metro { K ("메트로놈") }, count { K ("카운트인") };
    Meter mMeter;
    TextButton addAudio { K ("+ 오디오") }, addInst { K ("+ 악기") }, addDrum { K ("+ 드럼") }, zOut { "-" }, zIn { "+" };
    TextButton audioSet { K ("오디오 설정") }, exportB { K ("WAV 내보내기") }, saveB { K ("저장") }, saveAsB { K ("다른 이름으로") }, loadB { K ("열기") };
    Label status;

    Component headerCol;
    OwnedArray<TrackHeader> headers;
    Timeline timeline { *this };
    Viewport hView;          // 타임라인 가로 스크롤
    Component arrange;       // 헤더 + 타임라인
    Viewport vView;          // 세로 스크롤

    TabbedComponent tabs { TabbedButtonBar::TabsAtTop };
    FxPanel fxP { *this };
    DrumPanel drumP { *this };
    InstPanel instP { *this };
    InputPanel inputP { *this };

    std::unique_ptr<FileChooser> chooser;
    std::vector<float> tunerBuf = std::vector<float> (4096, 0.0f);
    int frame = 0;
    bool wasPlaying = false;
};
