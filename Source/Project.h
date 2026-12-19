#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <array>
#include <memory>
#include <vector>

using namespace juce;

// UTF-8 한글 문자열 헬퍼
inline String K (const char* s) { return String::fromUTF8 (s); }

//==============================================================================
// 이펙터 파라미터 (모든 트랙 공통 체인)
enum Prm
{
    gateOn, gateThr,
    drvOn, drvAmt, drvTone, drvLvl,
    cabOn, cabBright,
    eqOn, eqLow, eqMid, eqMidF, eqHigh,
    cmpOn, cmpThr, cmpRatio, cmpMakeup,
    chOn, chRate, chDepth, chMix,
    dlOn, dlTime, dlFb, dlMix,
    rvOn, rvSize, rvMix,
    NumPrm
};

struct PrmInfo { const char* id; float def, mn, mx, step; const char* label; const char* unit; };

inline const PrmInfo prmInfo[NumPrm] =
{
    { "gateOn", 0, 0, 1, 1, "", "" },          { "gateThr", -55, -90, -20, 1, "스레숄드", " dB" },
    { "drvOn", 0, 0, 1, 1, "", "" },           { "drvAmt", 0.4f, 0, 1, 0.01f, "게인", "" },
    { "drvTone", 0.6f, 0, 1, 0.01f, "톤", "" },  { "drvLvl", 0.5f, 0, 1, 0.01f, "레벨", "" },
    { "cabOn", 0, 0, 1, 1, "", "" },           { "cabBright", 0.5f, 0, 1, 0.01f, "밝기", "" },
    { "eqOn", 1, 0, 1, 1, "", "" },            { "eqLow", 0, -12, 12, 0.5f, "저음", " dB" },
    { "eqMid", 0, -12, 12, 0.5f, "중음", " dB" }, { "eqMidF", 800, 200, 3000, 10, "중음 주파수", " Hz" },
    { "eqHigh", 0, -12, 12, 0.5f, "고음", " dB" },
    { "cmpOn", 0, 0, 1, 1, "", "" },           { "cmpThr", -24, -50, 0, 1, "스레숄드", " dB" },
    { "cmpRatio", 4, 1, 20, 0.5f, "비율", ":1" }, { "cmpMakeup", 3, 0, 18, 0.5f, "메이크업", " dB" },
    { "chOn", 0, 0, 1, 1, "", "" },            { "chRate", 0.8f, 0.1f, 5, 0.05f, "속도", " Hz" },
    { "chDepth", 0.5f, 0, 1, 0.01f, "깊이", "" }, { "chMix", 0.4f, 0, 1, 0.01f, "믹스", "" },
    { "dlOn", 0, 0, 1, 1, "", "" },            { "dlTime", 0.35f, 0.05f, 1.5f, 0.01f, "시간", " s" },
    { "dlFb", 0.3f, 0, 0.9f, 0.01f, "피드백", "" }, { "dlMix", 0.25f, 0, 1, 0.01f, "믹스", "" },
    { "rvOn", 0, 0, 1, 1, "", "" },            { "rvSize", 0.5f, 0, 1, 0.01f, "공간 크기", "" },
    { "rvMix", 0.2f, 0, 1, 0.01f, "믹스", "" },
};

struct Stage { const char* name; Prm on; std::vector<Prm> knobs; };
inline const std::vector<Stage>& stages()
{
    static const std::vector<Stage> s =
    {
        { "노이즈 게이트", gateOn, { gateThr } },
        { "드라이브", drvOn, { drvAmt, drvTone, drvLvl } },
        { "캐비닛 시뮬", cabOn, { cabBright } },
        { "EQ", eqOn, { eqLow, eqMid, eqMidF, eqHigh } },
        { "컴프레서", cmpOn, { cmpThr, cmpRatio, cmpMakeup } },
        { "코러스", chOn, { chRate, chDepth, chMix } },
        { "딜레이", dlOn, { dlTime, dlFb, dlMix } },
        { "리버브", rvOn, { rvSize, rvMix } },
    };
    return s;
}

struct FxParams
{
    std::array<std::atomic<float>, NumPrm> v;
    FxParams() { reset(); }
    void reset() { for (int i = 0; i < NumPrm; ++i) v[(size_t) i].store (prmInfo[i].def); }
    float operator[] (int i) const noexcept { return v[(size_t) i].load (std::memory_order_relaxed); }
    bool on (int i) const noexcept { return (*this)[i] > 0.5f; }
    void set (int i, float x) noexcept { v[(size_t) i].store (x); }
};

struct Preset { const char* name; std::vector<std::pair<Prm, float>> vals; };
inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> p =
    {
        { "플랫", {} },
        { "기타 클린", { {eqLow,1},{eqHigh,2},{cmpOn,1},{cmpThr,-22},{cmpRatio,3},{rvOn,1},{rvSize,0.5f},{rvMix,0.18f} } },
        { "기타 크런치", { {gateOn,1},{gateThr,-58},{drvOn,1},{drvAmt,0.45f},{drvTone,0.55f},{drvLvl,0.55f},{cabOn,1},{eqLow,2},{eqMid,2},{eqHigh,1},{rvOn,1},{rvSize,0.4f},{rvMix,0.14f} } },
        { "기타 하이게인 리드", { {gateOn,1},{gateThr,-52},{drvOn,1},{drvAmt,0.9f},{drvTone,0.5f},{drvLvl,0.45f},{cabOn,1},{cabBright,0.45f},{eqLow,2},{eqMid,3},{eqMidF,900},{dlOn,1},{dlTime,0.45f},{dlFb,0.35f},{dlMix,0.22f},{rvOn,1},{rvSize,0.6f},{rvMix,0.2f} } },
        { "앰비언트", { {eqHigh,2},{chOn,1},{chRate,0.6f},{chDepth,0.6f},{chMix,0.45f},{dlOn,1},{dlTime,0.5f},{dlFb,0.5f},{dlMix,0.35f},{rvOn,1},{rvSize,0.85f},{rvMix,0.4f} } },
        { "보컬", { {gateOn,1},{gateThr,-60},{eqLow,-3},{eqMid,-1},{eqMidF,400},{eqHigh,3},{cmpOn,1},{cmpThr,-24},{cmpRatio,4},{cmpMakeup,5},{rvOn,1},{rvSize,0.55f},{rvMix,0.18f} } },
        { "베이스", { {eqLow,3},{eqMid,1},{eqMidF,700},{cmpOn,1},{cmpThr,-20},{cmpRatio,4},{cmpMakeup,3} } },
        { "드럼 버스", { {cmpOn,1},{cmpThr,-18},{cmpRatio,3},{cmpMakeup,2},{rvOn,1},{rvSize,0.3f},{rvMix,0.08f} } },
    };
    return p;
}
inline void applyPreset (FxParams& f, int idx)
{
    f.reset();
    if (idx >= 0 && idx < (int) presets().size())
        for (auto& [k, v] : presets()[(size_t) idx].vals) f.set (k, v);
}

//==============================================================================
// 신스 파라미터
enum SynPrm { synWave, synCutoff, synReso, synAttack, synRelease, synOctave, NumSyn };
struct SynInfo { const char* id; float def, mn, mx, step; const char* label; };
inline const SynInfo synInfo[NumSyn] =
{
    { "wave", 0, 0, 3, 1, "파형" },
    { "cutoff", 1200, 100, 10000, 10, "필터" },
    { "reso", 0.3f, 0, 0.95f, 0.01f, "레조넌스" },
    { "attack", 0.005f, 0.001f, 1.0f, 0.001f, "어택" },
    { "release", 0.15f, 0.01f, 2.0f, 0.01f, "릴리스" },
    { "octave", 0, -2, 2, 1, "옥타브" },
};

//==============================================================================
enum class TrackType { audio, inst, drum };

struct Clip
{
    std::shared_ptr<AudioBuffer<float>> buf;   // mono
    int64 start = 0;                            // 곡 위치(샘플)
    std::vector<float> peaks;                   // 256샘플마다 최대값
    static constexpr int peakStep = 256;
    void computePeaks()
    {
        peaks.clear();
        auto* d = buf->getReadPointer (0);
        const int n = buf->getNumSamples();
        for (int i = 0; i < n; i += peakStep)
        {
            float m = 0;
            for (int j = i; j < jmin (n, i + peakStep); ++j) m = jmax (m, std::abs (d[j]));
            peaks.push_back (m);
        }
    }
};
using ClipList = std::vector<Clip>;

struct Note { int step, len, pitch; float vel; };
using NoteList = std::vector<Note>;

constexpr int MaxTracks = 16, NumInst = 8, NumPat = 4, Steps = 16, MaxBars = 256;

struct Track
{
    std::atomic<bool> active { false };
    TrackType type = TrackType::audio;
    String name;
    std::atomic<float> vol { 0.8f }, pan { 0 }, inGainDb { 0 };
    std::atomic<bool> mute { false }, solo { false }, arm { false };
    std::atomic<int> inCh { 0 };              // 활성 입력 채널 번호, -1 = IN1+IN2
    FxParams fx;
    std::array<std::atomic<float>, NumSyn> syn;
    std::shared_ptr<ClipList> clips = std::make_shared<ClipList>();
    std::shared_ptr<NoteList> notes = std::make_shared<NoteList>();

    Track() { resetSynth(); }
    void resetSynth() { for (int i = 0; i < NumSyn; ++i) syn[(size_t) i].store (synInfo[i].def); }
    float s (int i) const noexcept { return syn[(size_t) i].load (std::memory_order_relaxed); }
};

inline const char* instNames[NumInst] = { "킥", "스네어", "클랩", "하이햇 닫힘", "하이햇 열림", "로우 탐", "하이 탐", "크래시" };
enum Inst { kick, snare, clap, chh, ohh, tomL, tomH, crash };

struct Project
{
    std::atomic<double> bpm { 100 };
    std::atomic<int> bars { 8 };
    std::atomic<bool> loop { true }, metro { true }, countIn { true };
    std::atomic<float> master { 0.8f };
    std::array<Track, MaxTracks> tracks;

    std::atomic<float> pat[NumPat][NumInst][Steps];
    std::atomic<int> arr[MaxBars];
    std::atomic<float> swing { 0 };

    // 클립/노트 목록 교체, 트랙 추가·삭제, 트랜스포트 변경은 이 락 안에서 (오디오 스레드는 try-lock)
    SpinLock lock;

    Project() { resetDefault(); }

    double samplesPerStep (double sr) const { return sr * 60.0 / bpm.load() / 4.0; }
    int64 songLength (double sr) const { return (int64) std::llround (samplesPerStep (sr) * Steps * bars.load()); }

    void setPattern (int p, int inst, const char* s)
    {
        for (int i = 0; i < Steps && s[i] != 0; ++i)
            pat[p][inst][i] = s[i] == 'X' ? 1.0f : s[i] == 'x' ? 0.7f : 0.0f;
    }

    int addTrack (TrackType type, const String& name)
    {
        for (int i = 0; i < MaxTracks; ++i)
            if (! tracks[(size_t) i].active)
            {
                auto& t = tracks[(size_t) i];
                t.type = type; t.name = name; t.vol = type == TrackType::drum ? 0.85f : 0.8f; t.pan = 0; t.inGainDb = 0;
                t.mute = false; t.solo = false; t.arm = false; t.inCh = 0;
                t.fx.reset(); t.resetSynth();
                t.clips = std::make_shared<ClipList>(); t.notes = std::make_shared<NoteList>();
                t.active = true;
                return i;
            }
        return -1;
    }

    void resetDefault()
    {
        bpm = 100; bars = 8; loop = true; metro = true; countIn = true; master = 0.8f; swing = 0;
        for (auto& t : tracks) t.active = false;
        for (int p = 0; p < NumPat; ++p) for (int i = 0; i < NumInst; ++i) for (int s = 0; s < Steps; ++s) pat[p][i][s] = 0;
        setPattern (0, kick, "X-----x-X-x-----"); setPattern (0, snare, "----X-------X---"); setPattern (0, chh, "x-x-x-x-x-x-x-x-");
        setPattern (1, kick, "X-----x-X-x---x-"); setPattern (1, snare, "----X-------X--x"); setPattern (1, chh, "x-x-x-x-x-x-x-"); setPattern (1, ohh, "--------------x-");
        setPattern (2, kick, "X-----x-X-------"); setPattern (2, snare, "----X-------XxXX"); setPattern (2, tomH, "--------xx------"); setPattern (2, tomL, "----------xx----"); setPattern (2, chh, "x-x-x-x-");
        setPattern (3, kick, "X-------x-------"); setPattern (3, snare, "--------X-------"); setPattern (3, chh, "x-x-x-x-x-x-x-x-"); setPattern (3, crash, "X---------------");
        const int a[8] = { 3, 0, 0, 1, 0, 0, 0, 2 };
        for (int b = 0; b < MaxBars; ++b) arr[b] = a[b % 8];

        int d = addTrack (TrackType::drum, K ("드럼"));
        applyPreset (tracks[(size_t) d].fx, 7);

        int b = addTrack (TrackType::inst, K ("베이스 (예시)"));
        applyPreset (tracks[(size_t) b].fx, 6);
        auto nl = std::make_shared<NoteList>();
        const int roots[8] = { 40, 40, 45, 45, 43, 43, 40, 40 };
        for (int bar = 0; bar < 8; ++bar)
            for (int s = 0; s < 16; s += 2)
                nl->push_back ({ bar * 16 + s, 2, (s == 14 && (bar & 1)) ? roots[bar] + 12 : roots[bar], 0.8f });
        tracks[(size_t) b].notes = nl;

        int g = addTrack (TrackType::audio, K ("기타"));
        applyPreset (tracks[(size_t) g].fx, 2);
        tracks[(size_t) g].arm = true;

        int v = addTrack (TrackType::audio, K ("보컬"));
        applyPreset (tracks[(size_t) v].fx, 5);
        tracks[(size_t) v].inCh = 1;
    }
};
