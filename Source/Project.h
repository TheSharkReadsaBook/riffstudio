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
    octOn, octSub, octDry,
    wahOn, wahPos, wahSens, wahQ,
    fzOn, fzGain, fzTone, fzLvl,
    phOn, phRate, phDepth, phFb, phMix,
    flOn, flRate, flDepth, flFb, flMix,
    trOn, trRate, trDepth,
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
    { "octOn", 0, 0, 1, 1, "", "" },           { "octSub", 0.7f, 0, 1, 0.01f, "옥타브 아래", "" },
    { "octDry", 0.8f, 0, 1, 0.01f, "원음", "" },
    { "wahOn", 0, 0, 1, 1, "", "" },           { "wahPos", 0.3f, 0, 1, 0.01f, "페달 위치", "" },
    { "wahSens", 0.6f, 0, 1, 0.01f, "자동(감도)", "" }, { "wahQ", 0.5f, 0, 1, 0.01f, "날카로움", "" },
    { "fzOn", 0, 0, 1, 1, "", "" },            { "fzGain", 0.6f, 0, 1, 0.01f, "퍼즈", "" },
    { "fzTone", 0.5f, 0, 1, 0.01f, "톤", "" },  { "fzLvl", 0.4f, 0, 1, 0.01f, "레벨", "" },
    { "phOn", 0, 0, 1, 1, "", "" },            { "phRate", 0.5f, 0.05f, 5, 0.01f, "속도", " Hz" },
    { "phDepth", 0.7f, 0, 1, 0.01f, "깊이", "" }, { "phFb", 0.4f, -0.9f, 0.9f, 0.01f, "피드백", "" },
    { "phMix", 0.5f, 0, 1, 0.01f, "믹스", "" },
    { "flOn", 0, 0, 1, 1, "", "" },            { "flRate", 0.25f, 0.05f, 5, 0.01f, "속도", " Hz" },
    { "flDepth", 0.7f, 0, 1, 0.01f, "깊이", "" }, { "flFb", 0.5f, -0.9f, 0.9f, 0.01f, "피드백", "" },
    { "flMix", 0.5f, 0, 1, 0.01f, "믹스", "" },
    { "trOn", 0, 0, 1, 1, "", "" },            { "trRate", 5, 0.5f, 15, 0.1f, "속도", " Hz" },
    { "trDepth", 0.6f, 0, 1, 0.01f, "깊이", "" },
};
static_assert (sizeof (prmInfo) / sizeof (prmInfo[0]) == NumPrm, "prmInfo 와 Prm 순서를 맞춰 주세요");

struct Stage { const char* name; Prm on; std::vector<Prm> knobs; };
inline const std::vector<Stage>& stages()
{
    static const std::vector<Stage> s =
    {
        { "노이즈 게이트", gateOn, { gateThr } },
        { "옥타버", octOn, { octSub, octDry } },
        { "와우", wahOn, { wahPos, wahSens, wahQ } },
        { "퍼즈", fzOn, { fzGain, fzTone, fzLvl } },
        { "드라이브", drvOn, { drvAmt, drvTone, drvLvl } },
        { "캐비닛 시뮬", cabOn, { cabBright } },
        { "EQ", eqOn, { eqLow, eqMid, eqMidF, eqHigh } },
        { "컴프레서", cmpOn, { cmpThr, cmpRatio, cmpMakeup } },
        { "페이저", phOn, { phRate, phDepth, phFb, phMix } },
        { "플랜저", flOn, { flRate, flDepth, flFb, flMix } },
        { "코러스", chOn, { chRate, chDepth, chMix } },
        { "트레몰로", trOn, { trRate, trDepth } },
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
        { "기타 퍼즈 록", { {gateOn,1},{gateThr,-55},{fzOn,1},{fzGain,0.75f},{fzTone,0.45f},{fzLvl,0.4f},{cabOn,1},{cabBright,0.5f},{eqLow,2},{eqMid,1},{rvOn,1},{rvSize,0.4f},{rvMix,0.12f} } },
        { "기타 펑크 와우", { {wahOn,1},{wahPos,0.2f},{wahSens,0.8f},{wahQ,0.6f},{cmpOn,1},{cmpThr,-26},{cmpRatio,5},{cmpMakeup,5},{eqHigh,2},{rvOn,1},{rvSize,0.3f},{rvMix,0.1f} } },
        { "기타 서프 트레몰로", { {eqHigh,3},{trOn,1},{trRate,6},{trDepth,0.6f},{rvOn,1},{rvSize,0.8f},{rvMix,0.35f} } },
        { "기타 제트 플랜저", { {gateOn,1},{drvOn,1},{drvAmt,0.6f},{drvLvl,0.5f},{cabOn,1},{flOn,1},{flRate,0.2f},{flDepth,0.8f},{flFb,0.6f},{flMix,0.5f},{rvOn,1},{rvMix,0.15f} } },
        { "기타 페이저 클린", { {cmpOn,1},{cmpThr,-22},{cmpRatio,3},{phOn,1},{phRate,0.4f},{phDepth,0.7f},{phFb,0.5f},{phMix,0.5f},{rvOn,1},{rvMix,0.18f} } },
        { "기타 옥타브 퍼즈", { {gateOn,1},{octOn,1},{octSub,0.8f},{octDry,0.7f},{fzOn,1},{fzGain,0.8f},{fzTone,0.4f},{fzLvl,0.4f},{cabOn,1},{rvOn,1},{rvMix,0.1f} } },
        { "기타 블루스 오버드라이브", { {drvOn,1},{drvAmt,0.35f},{drvTone,0.5f},{drvLvl,0.6f},{cabOn,1},{cabBright,0.45f},{eqLow,1},{eqMid,3},{eqMidF,700},{eqHigh,-1},{rvOn,1},{rvSize,0.5f},{rvMix,0.2f} } },
        { "기타 클래식 록", { {gateOn,1},{gateThr,-60},{drvOn,1},{drvAmt,0.6f},{drvTone,0.6f},{drvLvl,0.5f},{cabOn,1},{cabBright,0.55f},{eqLow,2},{eqMid,2},{eqMidF,1000},{eqHigh,1},{rvOn,1},{rvSize,0.45f},{rvMix,0.14f} } },
        { "기타 메탈 리듬", { {gateOn,1},{gateThr,-48},{drvOn,1},{drvAmt,1.0f},{drvTone,0.55f},{drvLvl,0.42f},{cabOn,1},{cabBright,0.5f},{eqLow,4},{eqMid,-5},{eqMidF,650},{eqHigh,3},{cmpOn,1},{cmpThr,-20},{cmpRatio,3},{cmpMakeup,1} } },
        { "기타 메탈 리드", { {gateOn,1},{gateThr,-50},{drvOn,1},{drvAmt,1.0f},{drvTone,0.5f},{drvLvl,0.42f},{cabOn,1},{cabBright,0.5f},{eqLow,2},{eqMid,3},{eqMidF,1200},{eqHigh,1},{dlOn,1},{dlTime,0.42f},{dlFb,0.4f},{dlMix,0.25f},{rvOn,1},{rvSize,0.7f},{rvMix,0.22f} } },
        { "기타 재즈 클린", { {eqLow,3},{eqMid,-1},{eqMidF,1500},{eqHigh,-5},{cmpOn,1},{cmpThr,-24},{cmpRatio,2},{cmpMakeup,2},{rvOn,1},{rvSize,0.45f},{rvMix,0.15f} } },
        { "기타 컨트리 클린", { {cmpOn,1},{cmpThr,-28},{cmpRatio,6},{cmpMakeup,6},{eqLow,-1},{eqMid,1},{eqMidF,1800},{eqHigh,4},{dlOn,1},{dlTime,0.12f},{dlFb,0.1f},{dlMix,0.25f},{rvOn,1},{rvSize,0.35f},{rvMix,0.12f} } },
        { "기타 80년대 코러스 클린", { {cmpOn,1},{cmpThr,-24},{cmpRatio,4},{cmpMakeup,4},{eqHigh,3},{chOn,1},{chRate,0.9f},{chDepth,0.55f},{chMix,0.5f},{dlOn,1},{dlTime,0.38f},{dlFb,0.3f},{dlMix,0.22f},{rvOn,1},{rvSize,0.7f},{rvMix,0.28f} } },
        { "기타 그런지", { {gateOn,1},{gateThr,-55},{fzOn,1},{fzGain,0.7f},{fzTone,0.35f},{fzLvl,0.45f},{cabOn,1},{cabBright,0.4f},{eqLow,3},{eqMid,2},{eqMidF,500},{chOn,1},{chRate,0.5f},{chDepth,0.3f},{chMix,0.25f},{rvOn,1},{rvMix,0.1f} } },
        { "기타 슈게이즈", { {fzOn,1},{fzGain,0.85f},{fzTone,0.55f},{fzLvl,0.35f},{cabOn,1},{cabBright,0.6f},{chOn,1},{chRate,0.3f},{chDepth,0.8f},{chMix,0.5f},{dlOn,1},{dlTime,0.6f},{dlFb,0.55f},{dlMix,0.4f},{rvOn,1},{rvSize,0.95f},{rvMix,0.55f} } },
        { "기타 펑크 클린", { {cmpOn,1},{cmpThr,-30},{cmpRatio,8},{cmpMakeup,7},{eqLow,-3},{eqMid,2},{eqMidF,1600},{eqHigh,3},{rvOn,1},{rvSize,0.25f},{rvMix,0.08f} } },
        { "기타 어쿠스틱 느낌", { {eqLow,-2},{eqMid,-3},{eqMidF,450},{eqHigh,5},{cmpOn,1},{cmpThr,-22},{cmpRatio,3},{cmpMakeup,3},{chOn,1},{chRate,0.4f},{chDepth,0.15f},{chMix,0.15f},{rvOn,1},{rvSize,0.5f},{rvMix,0.2f} } },
        { "기타 빈티지 트레몰로 블루스", { {drvOn,1},{drvAmt,0.25f},{drvTone,0.45f},{drvLvl,0.65f},{cabOn,1},{cabBright,0.4f},{eqMid,2},{trOn,1},{trRate,4.5f},{trDepth,0.5f},{rvOn,1},{rvSize,0.6f},{rvMix,0.3f} } },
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

constexpr int MaxTracks = 16, NumInst = 8, NumPat = 4, MaxSteps = 32, MaxBars = 512;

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

    std::atomic<float> pat[NumPat][NumInst][MaxSteps];
    std::atomic<int> sigNum { 4 }, sigDen { 4 };   // 박자표 (예: 3/4, 6/8)
    std::atomic<int> arr[MaxBars];
    std::atomic<float> swing { 0 };

    // 클립/노트 목록 교체, 트랙 추가·삭제, 트랜스포트 변경은 이 락 안에서 (오디오 스레드는 try-lock)
    SpinLock lock;

    Project() { resetDefault(); }

    double samplesPerStep (double sr) const { return sr * 60.0 / bpm.load() / 4.0; }
    int stepsPerBeat() const { return 16 / sigDen.load(); }               // 16분음표 기준
    int stepsPerBar() const { return sigNum.load() * stepsPerBeat(); }
    int64 barLength (double sr) const { return (int64) std::llround (samplesPerStep (sr) * stepsPerBar()); }
    int64 songLength (double sr) const { return (int64) std::llround (samplesPerStep (sr) * stepsPerBar() * bars.load()); }

    void setPattern (int p, int inst, const char* s)
    {
        for (int i = 0; i < MaxSteps && s[i] != 0; ++i)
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
        sigNum = 4; sigDen = 4;
        for (int p = 0; p < NumPat; ++p) for (int i = 0; i < NumInst; ++i) for (int s = 0; s < MaxSteps; ++s) pat[p][i][s] = 0;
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
