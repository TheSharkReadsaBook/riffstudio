#pragma once
#include "Dsp.h"

//==============================================================================
// 오디오 장치 콜백: 입력 라우팅, 모니터링, 녹음, MIDI, 튜너 버퍼
class Engine : public AudioIODeviceCallback,
               public MidiInputCallback
{
public:
    explicit Engine (Project& p) : proj (p), rt (p, true) { fifoBuf.resize (32768); midiEvents.resize (4096); }

    Project& proj;
    Renderer rt;

    std::atomic<int> midiTarget { -1 };          // 실시간 MIDI 를 받을 악기 트랙
    std::atomic<int> tunerTrack { -1 };          // 튜너/입력 미터가 볼 오디오 트랙
    std::atomic<bool> monitorOn { true };
    std::atomic<float> inPeak { 0 }, outPeak { 0 };
    std::atomic<int> userOffsetMs { 0 };
    double sampleRate() const { return sr; }
    int deviceLatency() const { return latency; }
    int blockSize() const { return block; }

    //==========================================================================
    void audioDeviceAboutToStart (AudioIODevice* d) override
    {
        const SpinLock::ScopedLockType sl (proj.lock);
        sr = d->getCurrentSampleRate();
        block = d->getCurrentBufferSizeSamples();
        cap = jmax (block, 4096) * 2;
        rt.prepare (sr, cap);
        outBuf.setSize (2, cap);
        posArr.assign ((size_t) cap, 0);
        for (auto& b : liveIn) b.assign ((size_t) cap, 0.0f);
        latency = d->getInputLatencyInSamples() + d->getOutputLatencyInSamples();
        collector.reset (sr);
        prepared = true;
    }
    void audioDeviceStopped() override {}

    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut,
                                           int n, const AudioIODeviceCallbackContext&) override
    {
        auto silence = [&] { for (int c = 0; c < numOut; ++c) if (out[c]) FloatVectorOperations::clear (out[c], n); };
        if (! prepared || n > cap) { silence(); return; }

        // 트랙별 입력 (녹음 대기 오디오 트랙만)
        const float* live[MaxTracks] {};
        float ip = 0;
        const int tunerT = tunerTrack;
        for (int t = 0; t < MaxTracks; ++t)
        {
            auto& tr = proj.tracks[(size_t) t];
            const bool want = tr.active && tr.type == TrackType::audio && (tr.arm || t == tunerT);
            if (! want) continue;
            auto& dst = liveIn[(size_t) t];
            const int ch = tr.inCh;
            const float g = Decibels::decibelsToGain ((float) tr.inGainDb);
            if (numIn <= 0) FloatVectorOperations::clear (dst.data(), n);
            else if (ch < 0 && numIn >= 2)
            {
                FloatVectorOperations::copyWithMultiply (dst.data(), in[0], g * 0.5f, n);
                FloatVectorOperations::addWithMultiply (dst.data(), in[1], g * 0.5f, n);
            }
            else FloatVectorOperations::copyWithMultiply (dst.data(), in[jlimit (0, numIn - 1, jmax (0, ch))], g, n);
            if (tr.arm && monitorOn) live[t] = dst.data();
            if (t == tunerT)
            {
                auto r = FloatVectorOperations::findMinAndMax (dst.data(), n);
                ip = jmax (std::abs (r.getStart()), std::abs (r.getEnd()));
                pushTuner (dst.data(), n);
            }
        }
        inPeak = jmax (ip, inPeak.load() * 0.9f);

        // MIDI 입력
        MidiBuffer midi;
        collector.removeNextBlockOfMessages (midi, n);

        const SpinLock::ScopedTryLockType sl (proj.lock);
        if (! sl.isLocked()) { silence(); return; }

        if (const int d = drumPreview.exchange (-1); d >= 0) rt.previewDrum (d, 0.9f);

        const int mt = midiTarget;
        for (const auto m : midi)
        {
            const auto msg = m.getMessage();
            if (msg.isNoteOn())
            {
                rt.liveNoteOn (mt, msg.getNoteNumber(), msg.getFloatVelocity(), m.samplePosition);
                pushMidiEvent (m.samplePosition, msg.getNoteNumber(), msg.getFloatVelocity(), true);
            }
            else if (msg.isNoteOff())
            {
                rt.liveNoteOff (mt, msg.getNoteNumber());
                pushMidiEvent (m.samplePosition, msg.getNoteNumber(), 0, false);
            }
            else if (msg.isAllNotesOff() || msg.isAllSoundOff()) rt.allNotesOff();
        }

        rt.process (outBuf, n, live, posArr.data());

        // 녹음: 곡 위치 0 이상인 구간만 (카운트인 제외)
        if (recording)
            for (int t = 0; t < MaxTracks; ++t)
            {
                auto& r = rec[(size_t) t];
                if (r.buf.empty()) continue;
                auto& tr = proj.tracks[(size_t) t];
                if (! tr.active) continue;
                const float* src = liveIn[(size_t) t].data();
                for (int i = 0; i < n; ++i)
                {
                    if (posArr[(size_t) i] == Renderer::noPos || posArr[(size_t) i] < 0) continue;
                    if (r.first == Renderer::noPos) r.first = posArr[(size_t) i];
                    if (r.write < (int64) r.buf.size()) r.buf[(size_t) r.write++] = src[i];
                }
            }

        auto r = outBuf.findMinMax (0, 0, n);
        outPeak = jmax (std::abs (r.getStart()), std::abs (r.getEnd()), outPeak.load() * 0.9f);

        for (int c = 0; c < numOut; ++c)
        {
            if (out[c] == nullptr) continue;
            if (c < 2) FloatVectorOperations::copy (out[c], outBuf.getReadPointer (c), n);
            else FloatVectorOperations::clear (out[c], n);
        }
        if (numOut == 1 && out[0]) FloatVectorOperations::add (out[0], outBuf.getReadPointer (1), n);
    }

    void handleIncomingMidiMessage (MidiInput*, const MidiMessage& m) override { collector.addMessageToQueue (m); }

    //==========================================================================
    // 트랜스포트 (메시지 스레드에서 호출)
    bool isPlaying() const { return rt.playing; }
    bool isRecording() const { return recording; }
    int64 position() const { return rt.uiPos; }

    void play (bool record)
    {
        if (rt.playing) return;
        const int64 songLen = proj.songLength (sr);
        int64 start = stopPos >= songLen ? 0 : jmax ((int64) 0, stopPos);

        if (record)
        {
            // 녹음 버퍼는 오디오 스레드 밖에서 미리 할당
            const size_t len = (size_t) (songLen - start + (int64) (sr * 2));
            for (int t = 0; t < MaxTracks; ++t)
            {
                auto& tr = proj.tracks[(size_t) t];
                auto& r = rec[(size_t) t];
                r = {};
                if (tr.active && tr.type == TrackType::audio && tr.arm) r.buf.assign (len, 0.0f);
            }
            midiRec.clear();
        }

        const SpinLock::ScopedLockType sl (proj.lock);
        rt.recordMode = record;
        rt.reachedEnd = false;
        recStartPos = start;
        if (record && proj.countIn) start -= (int64) std::llround (proj.samplesPerStep (sr) * Steps);
        rt.locate (start);
        recording = record;
        rt.playing = true;
    }

    // 녹음이 끝났으면 true (UI 가 새 클립을 다시 그리도록)
    bool stop()
    {
        bool wasRec;
        {
            const SpinLock::ScopedLockType sl (proj.lock);
            if (! rt.playing && ! rt.reachedEnd && ! recording) { stopPos = 0; rt.locate (0); return false; }
            rt.playing = false;
            rt.allNotesOff();
            wasRec = recording;
            recording = false;
            stopPos = rt.reachedEnd ? 0 : jmax ((int64) 0, rt.pos);
            rt.reachedEnd = false;
            rt.locate (stopPos);
        }
        if (wasRec) finishRecording();
        return wasRec;
    }

    void locate (int64 p)
    {
        const SpinLock::ScopedLockType sl (proj.lock);
        p = jlimit ((int64) 0, proj.songLength (sr), p);
        stopPos = p;
        if (! recording) rt.locate (p);
    }

    bool checkReachedEnd() { return rt.reachedEnd.load(); }

    // 클립 목록 교체 (오디오 스레드와 안전하게)
    void setClips (int t, std::shared_ptr<ClipList> list)
    {
        { const SpinLock::ScopedLockType sl (proj.lock); std::swap (proj.tracks[(size_t) t].clips, list); }
    }
    void setNotes (int t, std::shared_ptr<NoteList> list)
    {
        { const SpinLock::ScopedLockType sl (proj.lock); std::swap (proj.tracks[(size_t) t].notes, list); }
    }

    // 튜너용 최근 입력 읽기 (메시지 스레드)
    int readTuner (float* dst, int max)
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead (jmin (max, fifo.getNumReady()), s1, n1, s2, n2);
        if (n1 > 0) std::copy (fifoBuf.begin() + s1, fifoBuf.begin() + s1 + n1, dst);
        if (n2 > 0) std::copy (fifoBuf.begin() + s2, fifoBuf.begin() + s2 + n2, dst + n1);
        fifo.finishedRead (n1 + n2);
        return n1 + n2;
    }

    // 녹음 중 들어온 MIDI 이벤트 → 노트 (메시지 스레드, 타이머에서 호출)
    void pollMidiEvents()
    {
        int s1, n1, s2, n2;
        midiFifo.prepareToRead (midiFifo.getNumReady(), s1, n1, s2, n2);
        auto take = [&] (int s, int n) { for (int i = 0; i < n; ++i) handleRecordedEvent (midiEvents[(size_t) (s + i)]); };
        take (s1, n1); take (s2, n2);
        midiFifo.finishedRead (n1 + n2);
    }

    std::function<void (int track)> onClipsChanged;

    // 미리 듣기 (메시지 스레드에서 안전하게)
    std::atomic<int> drumPreview { -1 };
    void previewNote (int note, bool on)
    {
        if (! prepared) return;
        auto m = on ? MidiMessage::noteOn (1, note, (uint8) 100) : MidiMessage::noteOff (1, note);
        m.setTimeStamp (Time::getMillisecondCounterHiRes() * 0.001);
        collector.addMessageToQueue (m);
    }

private:
    struct Rec { std::vector<float> buf; int64 write = 0; int64 first = Renderer::noPos; };
    struct MidiEv { int64 pos; int note; float vel; bool on; int track; };

    void pushTuner (const float* d, int n)
    {
        int s1, n1, s2, n2;
        fifo.prepareToWrite (n, s1, n1, s2, n2);
        if (n1 > 0) std::copy (d, d + n1, fifoBuf.begin() + s1);
        if (n2 > 0) std::copy (d + n1, d + n1 + n2, fifoBuf.begin() + s2);
        fifo.finishedWrite (n1 + n2);
    }

    void pushMidiEvent (int offset, int note, float vel, bool on)
    {
        if (! recording) return;
        const int64 p = posArr.empty() ? Renderer::noPos : rt.pos + offset; // 대략적인 위치 (블록 시작 기준)
        int s1, n1, s2, n2;
        midiFifo.prepareToWrite (1, s1, n1, s2, n2);
        if (n1 > 0) midiEvents[(size_t) s1] = { p, note, vel, on, midiTarget.load() };
        midiFifo.finishedWrite (n1);
    }

    void handleRecordedEvent (const MidiEv& e)
    {
        if (! isPositiveAndBelow (e.track, MaxTracks) || e.pos < 0) return;
        const double sps = proj.samplesPerStep (sr);
        if (e.on) { midiRec[e.note] = e; return; }
        auto it = midiRec.find (e.note);
        if (it == midiRec.end()) return;
        const auto st = it->second;
        midiRec.erase (it);
        auto& tr = proj.tracks[(size_t) st.track];
        if (! tr.active || tr.type != TrackType::inst || ! tr.arm) return;
        const int s0 = (int) std::llround ((double) st.pos / sps);
        const int s1 = (int) std::llround ((double) e.pos / sps);
        if (s0 >= proj.bars * Steps) return;
        auto nl = std::make_shared<NoteList> (*tr.notes);
        nl->push_back ({ s0, jmax (1, s1 - s0), st.note, st.vel });
        setNotes (st.track, nl);
        if (onClipsChanged) onClipsChanged (st.track);
    }

    void finishRecording()
    {
        const int64 comp = latency + (int64) std::llround (userOffsetMs.load() * sr / 1000.0);
        for (int t = 0; t < MaxTracks; ++t)
        {
            auto& r = rec[(size_t) t];
            if (r.buf.empty() || r.write < (int64) (sr * 0.05) || r.first == Renderer::noPos) { r = {}; continue; }
            int64 start = r.first - comp, skip = 0;
            if (start < 0) { skip = -start; start = 0; }
            const int len = (int) (r.write - skip);
            if (len <= 0) { r = {}; continue; }
            auto buf = std::make_shared<AudioBuffer<float>> (1, len);
            buf->copyFrom (0, 0, r.buf.data() + skip, len);
            Clip c; c.buf = buf; c.start = start; c.computePeaks();
            auto list = std::make_shared<ClipList> (*proj.tracks[(size_t) t].clips);
            list->push_back (std::move (c));
            setClips (t, list);
            r = {};
            if (onClipsChanged) onClipsChanged (t);
        }
    }

    double sr = 48000;
    int block = 512, cap = 0, latency = 0;
    bool prepared = false;
    std::atomic<bool> recording { false };
    int64 stopPos = 0, recStartPos = 0;
    AudioBuffer<float> outBuf;
    std::vector<int64> posArr;
    std::array<std::vector<float>, MaxTracks> liveIn;
    std::array<Rec, MaxTracks> rec;
    AbstractFifo fifo { 32768 };
    std::vector<float> fifoBuf;
    AbstractFifo midiFifo { 4096 };
    std::vector<MidiEv> midiEvents;
    std::map<int, MidiEv> midiRec;
    MidiMessageCollector collector;
};
