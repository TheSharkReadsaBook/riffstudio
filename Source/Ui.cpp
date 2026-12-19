#include "Ui.h"

//==============================================================================
// TrackHeader
TrackHeader::TrackHeader (MainComponent& m, int index) : idx (index), mc (m)
{
    auto& t = mc.proj.tracks[(size_t) idx];
    name.setText (t.name, dontSendNotification);
    name.setEditable (false, true);
    name.setFont (Font (FontOptions (15.0f, Font::bold)));
    name.onTextChange = [this] { mc.proj.tracks[(size_t) idx].name = name.getText(); };
    addAndMakeVisible (name);

    for (auto* b : { &mute, &solo, &arm, &del }) { styleButton (*b, b != &del); addAndMakeVisible (*b); }
    arm.setColour (TextButton::buttonOnColourId, Col::rec);
    arm.setColour (TextButton::textColourOnId, Colours::white);
    mute.onClick = [this] { mc.proj.tracks[(size_t) idx].mute = mute.getToggleState(); };
    solo.onClick = [this] { mc.proj.tracks[(size_t) idx].solo = solo.getToggleState(); };
    arm.onClick = [this] { mc.proj.tracks[(size_t) idx].arm = arm.getToggleState(); mc.refreshAll(); };
    del.onClick = [this] { mc.deleteTrack (idx); };
    del.setTooltip (K ("트랙 삭제"));
    if (t.type == TrackType::drum) arm.setVisible (false);

    if (t.type == TrackType::audio)
    {
        mc.fillInputChoices (input, idx);
        input.onChange = [this] { mc.proj.tracks[(size_t) idx].inCh = input.getSelectedId() == 1 ? -1 : input.getSelectedId() - 2; };
        addAndMakeVisible (input);
        addAndMakeVisible (inMeter);
    }

    for (auto* s : { &vol, &pan })
    {
        s->setSliderStyle (Slider::LinearHorizontal);
        s->setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible (*s);
    }
    vol.setRange (0, 1.2, 0.01); vol.setDoubleClickReturnValue (true, 0.8);
    pan.setRange (-1, 1, 0.01); pan.setDoubleClickReturnValue (true, 0);
    vol.setTooltip (K ("볼륨")); pan.setTooltip (K ("팬"));
    vol.onValueChange = [this] { mc.proj.tracks[(size_t) idx].vol = (float) vol.getValue(); };
    pan.onValueChange = [this] { mc.proj.tracks[(size_t) idx].pan = (float) pan.getValue(); };
    refresh();
}

void TrackHeader::refresh()
{
    auto& t = mc.proj.tracks[(size_t) idx];
    mute.setToggleState (t.mute, dontSendNotification);
    solo.setToggleState (t.solo, dontSendNotification);
    arm.setToggleState (t.arm, dontSendNotification);
    vol.setValue (t.vol, dontSendNotification);
    pan.setValue (t.pan, dontSendNotification);
    if (t.type == TrackType::audio) input.setSelectedId (t.inCh < 0 ? 1 : t.inCh + 2, dontSendNotification);
    name.setText (t.name, dontSendNotification);
    repaint();
}

void TrackHeader::resized()
{
    auto r = getLocalBounds().reduced (8, 5).withTrimmedLeft (4);
    auto r1 = r.removeFromTop (24);
    del.setBounds (r1.removeFromRight (26)); name.setBounds (r1);
    r.removeFromTop (3);
    auto r2 = r.removeFromTop (24);
    for (auto* b : { &mute, &solo, &arm }) { if (b->isVisible()) { b->setBounds (r2.removeFromLeft (30)); r2.removeFromLeft (4); } }
    input.setBounds (r2.withTrimmedLeft (2));
    r.removeFromTop (3);
    auto r3 = r.removeFromTop (20);
    if (inMeter.isVisible()) inMeter.setBounds (getLocalBounds().removeFromBottom (4).reduced (8, 0));
    vol.setBounds (r3.removeFromLeft (r3.getWidth() * 6 / 10)); pan.setBounds (r3.withTrimmedLeft (6));
}

void TrackHeader::paint (Graphics& g)
{
    auto& t = mc.proj.tracks[(size_t) idx];
    g.fillAll (mc.sel == idx ? Col::p2 : Col::p1);
    g.setColour (Col::forType (t.type)); g.fillRect (0, 0, 4, getHeight());
    g.setColour (Col::line); g.drawHorizontalLine (getHeight() - 1, 0, (float) getWidth());
    if (t.type != TrackType::audio)
    {
        g.setColour (Col::dim); g.setFont (12.0f);
        g.drawText (t.type == TrackType::drum ? K ("드럼 머신") : K ("악기 · MIDI"), getLocalBounds().reduced (10, 5).withTrimmedTop (27).withHeight (24), Justification::centredRight);
    }
}

void TrackHeader::mouseDown (const MouseEvent&) { mc.select (idx); }

//==============================================================================
// Timeline
double Timeline::samplesPerPixel() const { return mc.samplesPerStep() * mc.proj.stepsPerBar() / pxPerBar; }
int64 Timeline::snap (int64 p, bool free) const
{
    if (free) return jmax ((int64) 0, p);
    const double s = mc.samplesPerStep();
    return jmax ((int64) 0, (int64) std::llround (std::round ((double) p / s) * s));
}

void Timeline::updateSize()
{
    const int w = (int) (pxPerBar * (float) mc.proj.bars) + 200;
    setSize (w, rulerH + Timeline::rowH * (int) mc.rows().size() + 40);
}

void Timeline::paint (Graphics& g)
{
    auto& proj = mc.proj;
    const int bars = proj.bars, beats = proj.sigNum, spbar = proj.stepsPerBar();
    const float B = pxPerBar;
    const auto clipR = g.getClipBounds();
    g.fillAll (Colour (0xff0d0f12));

    // 눈금자
    g.setColour (Col::p1); g.fillRect (0, 0, getWidth(), rulerH);
    if (proj.loop) { g.setColour (Col::ac.withAlpha (0.18f)); g.fillRect (0.0f, 0.0f, B * (float) bars, (float) rulerH); }
    g.setFont (11.0f);
    for (int b = 0; b <= bars; ++b)
    {
        const float x = (float) b * B;
        g.setColour (Colour (0xff4a515c)); g.drawVerticalLine ((int) x, 8, (float) rulerH);
        if (b < bars)
        {
            g.setColour (Col::dim); g.drawText (String (b + 1), (int) x + 4, 2, 40, 14, Justification::left);
            for (int q = 1; q < beats; ++q) { g.setColour (Colour (0xff4a515c)); g.drawVerticalLine ((int) (x + (float) q * B / (float) beats), 18, (float) rulerH); }
        }
    }

    const auto rws = mc.rows();
    const double spp = samplesPerPixel();
    for (size_t row = 0; row < rws.size(); ++row)
    {
        const int t = rws[row];
        auto& tr = proj.tracks[(size_t) t];
        const int y = rulerH + (int) row * rowH;
        if (y > clipR.getBottom() || y + rowH < clipR.getY()) continue;
        g.setColour (mc.sel == t ? Colour (0xff15181c) : Colour (0xff0f1114)); g.fillRect (0, y, getWidth(), rowH - 1);
        g.setColour (Colour (0xff0a0b0d)); g.fillRect ((int) (B * (float) bars), y, getWidth(), rowH - 1);
        for (int b = 0; b < bars; ++b)
            for (int q = 0; q < beats; ++q)
            {
                g.setColour (q ? Colour (0xff1d2127) : Colour (0xff2c323b));
                g.drawVerticalLine ((int) ((float) b * B + (float) q * B / (float) beats), (float) y, (float) (y + rowH - 1));
            }
        g.setColour (Col::line); g.drawHorizontalLine (y + rowH - 1, 0, (float) getWidth());
        const auto col = Col::forType (tr.type);

        if (tr.type == TrackType::audio)
        {
            const auto clips = tr.clips;   // shared_ptr 복사 (메시지 스레드만 교체)
            for (size_t ci = 0; ci < clips->size(); ++ci)
            {
                auto& c = (*clips)[ci];
                const float x = (float) ((double) c.start / spp), w = (float) ((double) c.buf->getNumSamples() / spp);
                if (x > (float) clipR.getRight() || x + w < (float) clipR.getX()) continue;
                const bool selc = mc.selClipTrack == t && mc.selClipIdx == ci;
                Rectangle<float> cr (x, (float) y + 3, w, (float) rowH - 7);
                g.setColour (col.withAlpha (selc ? 0.35f : 0.18f)); g.fillRect (cr);
                g.setColour (selc ? Colours::white : col); g.drawRect (cr, 1.0f);
                g.setColour (col);
                const float mid = cr.getCentreY(), amp = cr.getHeight() * 0.5f - 4;
                const int px0 = jmax ((int) x, clipR.getX()), px1 = jmin ((int) (x + w), clipR.getRight());
                for (int px = px0; px < px1; ++px)
                {
                    const double s0 = ((double) px - x) * spp, s1 = s0 + spp;
                    const int i0 = (int) (s0 / Clip::peakStep), i1 = jmax (i0 + 1, (int) (s1 / Clip::peakStep));
                    float m = 0;
                    for (int i = i0; i < i1 && i < (int) c.peaks.size(); ++i) m = jmax (m, c.peaks[(size_t) i]);
                    const float h = jmax (0.5f, jmin (1.0f, m) * amp);
                    g.fillRect ((float) px, mid - h, 1.0f, h * 2);
                }
            }
            Engine::LiveRec lr;
            if (mc.eng.liveRecording (t, lr))
            {
                const float x = (float) ((double) lr.first / spp), w = (float) ((double) (lr.numPeaks * Clip::peakStep) / spp);
                Rectangle<float> cr (x, (float) y + 3, jmax (2.0f, w), (float) rowH - 7);
                g.setColour (Col::rec.withAlpha (0.25f)); g.fillRect (cr);
                g.setColour (Col::rec); g.drawRect (cr, 1.0f);
                g.setFont (Font (FontOptions (11.0f, Font::bold))); g.drawText (K ("● 녹음 중"), cr.reduced (4, 2).toNearestInt(), Justification::topLeft);
                const float mid = cr.getCentreY(), amp = cr.getHeight() * 0.5f - 4;
                const int px0 = jmax ((int) x, clipR.getX()), px1 = jmin ((int) (x + w), clipR.getRight());
                for (int px = px0; px < px1; ++px)
                {
                    const double s0 = ((double) px - x) * spp, s1 = s0 + spp;
                    const int64 i0 = (int64) (s0 / Clip::peakStep), i1 = jmax (i0 + 1, (int64) (s1 / Clip::peakStep));
                    float m = 0;
                    for (int64 i = i0; i < i1 && i < lr.numPeaks; ++i) m = jmax (m, lr.peaks[(size_t) i]);
                    const float h = jmax (0.5f, jmin (1.0f, m) * amp);
                    g.fillRect ((float) px, mid - h, 1.0f, h * 2);
                }
            }
            else if (clips->empty())
            {
                g.setColour (Colour (0xff5b636e)); g.setFont (12.0f);
                g.drawText (tr.arm ? K ("● 녹음 대기 중 · R 키로 녹음") : K ("비어 있음 · ●로 녹음 대기"), 10, y, 400, rowH, Justification::centredLeft);
            }
        }
        else if (tr.type == TrackType::drum)
        {
            const float rh = (float) (rowH - 30) / NumInst;
            for (int b = 0; b < bars; ++b)
            {
                const int pid = proj.arr[b];
                const float x = (float) b * B;
                if (! isPositiveAndBelow (pid, NumPat)) { g.setColour (Colour (0xff5b636e)); g.drawText ("-", (int) x + 8, y + 4, 20, 16, Justification::left); continue; }
                Rectangle<float> cr (x + 2, (float) y + 3, B - 4, (float) rowH - 7);
                g.setColour (col.withAlpha (0.16f)); g.fillRect (cr);
                g.setColour (col); g.drawRect (cr, 1.0f);
                g.setFont (Font (FontOptions (14.0f, Font::bold))); g.drawText (String::charToString ((juce_wchar) ('A' + pid)), (int) x + 8, y + 5, 20, 16, Justification::left);
                for (int i = 0; i < NumInst; ++i)
                    for (int s = 0; s < spbar; ++s)
                        if (const float v = proj.pat[pid][i][s]; v > 0)
                        {
                            g.setColour (col.withAlpha (0.4f + v * 0.6f));
                            g.fillRect (x + 4 + (float) s * (B - 8) / (float) spbar, (float) y + 24 + (float) i * rh, jmax (2.0f, (B - 8) / (float) spbar - 2), jmax (2.0f, rh - 1));
                        }
            }
        }
        else
        {
            const auto notes = tr.notes;
            int lo = 36, hi = 60;
            for (auto& n : *notes) { lo = jmin (lo, n.pitch); hi = jmax (hi, n.pitch); }
            const float rh = (float) (rowH - 8) / (float) (hi - lo + 1), sw = B / (float) proj.stepsPerBar();
            g.setColour (col);
            for (auto& n : *notes) g.fillRect ((float) n.step * sw + 1, (float) y + 4 + (float) (hi - n.pitch) * rh, jmax (2.0f, (float) n.len * sw - 2), jmax (2.0f, rh));
            if (notes->empty())
            {
                g.setColour (Colour (0xff5b636e)); g.setFont (12.0f);
                g.drawText (K ("악기 탭에서 노트를 찍거나 MIDI 키보드로 녹음"), 10, y, 400, rowH, Justification::centredLeft);
            }
        }
    }

    g.setColour (Colours::white);
    g.fillRect (playheadX, 0, 2, getHeight());
}

void Timeline::mouseDown (const MouseEvent& e)
{
    auto& proj = mc.proj;
    dragMode = 0;
    const int64 p = (int64) ((double) e.x * samplesPerPixel());
    if (e.y < rulerH) { mc.eng.locate (snap (p, e.mods.isAltDown())); dragMode = 1; return; }
    const auto rws = mc.rows();
    const int row = (e.y - rulerH) / rowH;
    if (! isPositiveAndBelow (row, (int) rws.size())) return;
    const int t = rws[(size_t) row];
    auto& tr = proj.tracks[(size_t) t];
    mc.select (t);

    if (tr.type == TrackType::drum)
    {
        const int b = (int) ((float) e.x / pxPerBar);
        if (b >= proj.bars) return;
        int v = proj.arr[b];
        v = e.mods.isPopupMenu() ? -1 : (v < 0 ? 0 : v >= NumPat - 1 ? -1 : v + 1);
        proj.arr[b] = v;
        if (v >= 0) mc.drumPanel()->setPattern (v);
        mc.showTab (1);
        repaint();
        return;
    }
    if (tr.type == TrackType::inst) { mc.showTab (2); return; }

    // 오디오: 클립 선택/이동
    const auto clips = tr.clips;
    for (int ci = (int) clips->size() - 1; ci >= 0; --ci)
    {
        auto& c = (*clips)[(size_t) ci];
        if (p >= c.start && p < c.start + c.buf->getNumSamples())
        {
            mc.selClipTrack = t; mc.selClipIdx = (size_t) ci;
            dragMode = 2; dragStart0 = c.start; dragX0 = e.x;
            repaint();
            return;
        }
    }
    mc.selClipTrack = -1;
    mc.eng.locate (snap (p, e.mods.isAltDown()));
    repaint();
}

void Timeline::mouseDrag (const MouseEvent& e)
{
    if (dragMode == 1) mc.eng.locate (snap ((int64) ((double) e.x * samplesPerPixel()), e.mods.isAltDown()));
    else if (dragMode == 2 && mc.selClipTrack >= 0)
    {
        auto& tr = mc.proj.tracks[(size_t) mc.selClipTrack];
        auto list = std::make_shared<ClipList> (*tr.clips);
        if (mc.selClipIdx >= list->size()) return;
        (*list)[mc.selClipIdx].start = snap (dragStart0 + (int64) ((double) (e.x - dragX0) * samplesPerPixel()), e.mods.isAltDown());
        mc.eng.setClips (mc.selClipTrack, list);
        repaint();
    }
}
void Timeline::mouseUp (const MouseEvent&) { dragMode = 0; }

//==============================================================================
// FxPanel
void FxPanel::rebuild (int t)
{
    track = t;
    boxes.clear();
    removeAllChildren();
    content.removeAllChildren();
    view.setViewedComponent (&content, false);
    view.setScrollBarsShown (false, true);
    addAndMakeVisible (view);
    if (! isPositiveAndBelow (t, MaxTracks)) return;
    auto& tr = mc.proj.tracks[(size_t) t];

    head.setText (tr.name + K ("  · 이펙터 체인 (왼쪽부터 순서대로)"), dontSendNotification);
    head.setFont (Font (FontOptions (15.0f, Font::bold)));
    addAndMakeVisible (head);
    preset.clear();
    preset.setTextWhenNothingSelected (K ("프리셋 선택"));
    for (int i = 0; i < (int) presets().size(); ++i) preset.addItem (K (presets()[(size_t) i].name), i + 1);
    preset.onChange = [this]
    {
        const int i = preset.getSelectedId() - 1;
        if (i < 0) return;
        applyPreset (mc.proj.tracks[(size_t) track].fx, i);
        MessageManager::callAsync ([this, t = track] { rebuild (t); });
    };
    addAndMakeVisible (preset);
    styleButton (sync);
    sync.onClick = [this]
    {
        auto& fx = mc.proj.tracks[(size_t) track].fx;
        fx.set (dlTime, (float) (60.0 / mc.proj.bpm * 0.75)); fx.set (dlOn, 1);
        rebuild (track);
    };
    addAndMakeVisible (sync);

    for (auto& st : stages())
    {
        auto* b = boxes.add (new Box());
        b->title.setText (K (st.name), dontSendNotification);
        b->title.setFont (Font (FontOptions (14.0f, Font::bold)));
        b->addAndMakeVisible (b->title);
        styleButton (b->on, true);
        const Prm onId = st.on;
        b->on.setToggleState (tr.fx.on (onId), dontSendNotification);
        b->on.setButtonText (tr.fx.on (onId) ? "ON" : "OFF");
        b->on.onClick = [this, b, onId]
        {
            mc.proj.tracks[(size_t) track].fx.set (onId, b->on.getToggleState() ? 1.0f : 0.0f);
            b->on.setButtonText (b->on.getToggleState() ? "ON" : "OFF");
            b->setAlpha (b->on.getToggleState() ? 1.0f : 0.6f);
        };
        b->setAlpha (tr.fx.on (onId) ? 1.0f : 0.6f);
        b->addAndMakeVisible (b->on);
        for (auto k : st.knobs)
        {
            auto& info = prmInfo[k];
            auto* s = b->knobs.add (new Slider (Slider::RotaryHorizontalVerticalDrag, Slider::TextBoxBelow));
            s->setTextBoxStyle (Slider::TextBoxBelow, true, 58, 16);
            s->setRange (info.mn, info.mx, info.step);
            s->setValue (tr.fx[k], dontSendNotification);
            s->setDoubleClickReturnValue (true, info.def);
            s->setTextValueSuffix (K (info.unit));
            s->onValueChange = [this, s, k] { mc.proj.tracks[(size_t) track].fx.set (k, (float) s->getValue()); };
            b->addAndMakeVisible (s);
            auto* l = b->labels.add (new Label ({}, K (info.label)));
            l->setJustificationType (Justification::centred);
            l->setColour (Label::textColourId, Col::dim);
            l->setFont (FontOptions (12.0f));
            b->addAndMakeVisible (l);
        }
        content.addAndMakeVisible (b);
    }
    resized();
}

void FxPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    auto top = r.removeFromTop (28);
    sync.setBounds (top.removeFromRight (150)); top.removeFromRight (8);
    preset.setBounds (top.removeFromRight (180));
    head.setBounds (top);
    r.removeFromTop (6);
    view.setBounds (r);
    const int rowsN = 2, gap = 8, cols = (boxes.size() + rowsN - 1) / rowsN;
    if (cols == 0) return;
    const int cw = jmax (r.getWidth(), cols * 210 + gap * (cols - 1));
    const int ch = r.getHeight() - (cw > r.getWidth() ? view.getScrollBarThickness() : 0);
    content.setSize (cw, ch);
    const int w = (cw - gap * (cols - 1)) / cols, h = (ch - gap) / rowsN;
    for (int i = 0; i < boxes.size(); ++i)
        boxes[i]->setBounds ((i % cols) * (w + gap), (i / cols) * (h + gap), w, h);
}

//==============================================================================
// DrumPanel
DrumPanel::DrumPanel (MainComponent& m) : mc (m)
{
    for (int i = 0; i < NumPat; ++i)
    {
        patBtn[i].setButtonText (String::charToString ((juce_wchar) ('A' + i)));
        styleButton (patBtn[i]);
        patBtn[i].onClick = [this, i] { setPattern (i); };
        addAndMakeVisible (patBtn[i]);
    }
    for (auto* b : { &clear, &copy, &paste }) { styleButton (*b); addAndMakeVisible (*b); }
    clear.onClick = [this] { for (int i = 0; i < NumInst; ++i) for (int s = 0; s < MaxSteps; ++s) mc.proj.pat[cur][i][s] = 0; repaint(); mc.refreshAll(); };
    copy.onClick = [this] { for (int i = 0; i < NumInst; ++i) for (int s = 0; s < MaxSteps; ++s) clip[i][s] = mc.proj.pat[cur][i][s]; hasClip = true; };
    paste.onClick = [this] { if (! hasClip) return; for (int i = 0; i < NumInst; ++i) for (int s = 0; s < MaxSteps; ++s) mc.proj.pat[cur][i][s] = clip[i][s]; repaint(); mc.refreshAll(); };
    swing.setSliderStyle (Slider::LinearHorizontal);
    swing.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    swing.setRange (0, 0.6, 0.01);
    swing.onValueChange = [this] { mc.proj.swing = (float) swing.getValue(); };
    swingL.setText (K ("스윙"), dontSendNotification);
    hint.setText (K ("클릭: 보통 → 강세 → 끔 · 타임라인 드럼 줄 클릭: 마디 패턴 바꾸기 (우클릭 비우기)"), dontSendNotification);
    hint.setColour (Label::textColourId, Col::dim);
    for (auto* c : std::initializer_list<Component*> { &swing, &swingL, &hint }) addAndMakeVisible (c);
    setPattern (0);
}

void DrumPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 6).removeFromTop (32);
    for (auto& b : patBtn) { b.setBounds (r.removeFromLeft (36)); r.removeFromLeft (4); }
    r.removeFromLeft (10);
    swingL.setBounds (r.removeFromLeft (40)); swing.setBounds (r.removeFromLeft (120)); r.removeFromLeft (10);
    for (auto* b : { &clear, &copy, &paste }) { b->setBounds (r.removeFromLeft (b == &clear ? 96 : 70)); r.removeFromLeft (4); }
    hint.setBounds (r);
}

void DrumPanel::paint (Graphics& g)
{
    g.fillAll (Col::p1);
    swing.setValue (mc.proj.swing, dontSendNotification);
    auto r = gridArea();
    const int labelW = 110;
    const int spb = mc.proj.stepsPerBar(), spbeat = mc.proj.stepsPerBeat();
    const float cw = (float) (r.getWidth() - labelW) / (float) spb, rh = (float) r.getHeight() / NumInst;
    for (int i = 0; i < NumInst; ++i)
    {
        const float y = (float) r.getY() + (float) i * rh;
        g.setColour (Col::dim); g.setFont (13.0f);
        g.drawText (K (instNames[i]), r.getX(), (int) y, labelW - 6, (int) rh, Justification::centredLeft);
        for (int s = 0; s < spb; ++s)
        {
            const float v = mc.proj.pat[cur][i][s];
            Rectangle<float> c ((float) (r.getX() + labelW) + (float) s * cw + 1.5f, y + 1.5f, cw - 3, rh - 3);
            g.setColour (v >= 1 ? Col::drum : v > 0 ? Col::drum.withAlpha (0.55f) : ((s / spbeat) % 2 ? Colour (0xff383e48) : Col::p3));
            g.fillRoundedRectangle (c, 3);
            if (s == playStep) { g.setColour (Colours::white.withAlpha (0.5f)); g.drawRoundedRectangle (c, 3, 1.5f); }
        }
    }
}

void DrumPanel::mouseDown (const MouseEvent& e)
{
    auto r = gridArea();
    const int labelW = 110;
    if (! r.contains (e.getPosition()) || e.x < r.getX() + labelW) return;
    const int spb = mc.proj.stepsPerBar();
    const float cw = (float) (r.getWidth() - labelW) / (float) spb, rh = (float) r.getHeight() / NumInst;
    const int s = (int) ((float) (e.x - r.getX() - labelW) / cw), i = (int) ((float) (e.y - r.getY()) / rh);
    if (! isPositiveAndBelow (s, spb) || ! isPositiveAndBelow (i, NumInst)) return;
    auto& a = mc.proj.pat[cur][i][s];
    const float v = a;
    a = exactlyEqual (v, 0.0f) ? 0.7f : v < 1 ? 1.0f : 0.0f;
    if (a > 0 && ! mc.eng.isPlaying()) mc.eng.drumPreview = i;
    repaint();
    mc.refreshAll();
}

//==============================================================================
// PianoRoll
void PianoRoll::updateSize() { setSize (keyW + mc.proj.bars * mc.proj.stepsPerBar() * colW, (hi - lo + 1) * rowH); }

void PianoRoll::paint (Graphics& g)
{
    const auto clipR = g.getClipBounds();
    const int spb = mc.proj.stepsPerBar(), spbeat = mc.proj.stepsPerBeat();
    const int steps = mc.proj.bars * spb;
    for (int p = hi; p >= lo; --p)
    {
        const int y = (hi - p) * rowH;
        const bool blk = (1 << (p % 12)) & 0b010101001010;
        g.setColour (blk ? Colour (0xff14171b) : Colour (0xff1b1f25)); g.fillRect (keyW, y, getWidth(), rowH);
        g.setColour (p % 12 == 0 ? Colour (0xff3a414c) : Colour (0xff22262d)); g.drawHorizontalLine (y + rowH - 1, (float) keyW, (float) getWidth());
    }
    for (int s = 0; s <= steps; ++s)
    {
        const int x = keyW + s * colW;
        if (x < clipR.getX() - colW || x > clipR.getRight()) continue;
        g.setColour (s % spb == 0 ? Colour (0xff4b5360) : s % spbeat == 0 ? Colour (0xff2d333c) : Colour (0xff20242a));
        g.drawVerticalLine (x, 0, (float) getHeight());
    }
    if (isPositiveAndBelow (track, MaxTracks))
    {
        const auto notes = mc.proj.tracks[(size_t) track].notes;
        for (auto& n : *notes)
        {
            if (n.pitch < lo || n.pitch > hi) continue;
            Rectangle<float> r ((float) (keyW + n.step * colW) + 1, (float) ((hi - n.pitch) * rowH) + 1, (float) (n.len * colW) - 2, (float) rowH - 2);
            g.setColour (Col::syn.withAlpha (0.4f + n.vel * 0.6f)); g.fillRoundedRectangle (r, 2);
            g.setColour (Colours::black.withAlpha (0.5f)); g.drawRoundedRectangle (r, 2, 1);
        }
    }
    if (playX >= 0) { g.setColour (Colours::white); g.fillRect (keyW + playX, 0, 2, getHeight()); }
    // 건반 (스크롤해도 왼쪽에 고정)
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    for (int p = hi; p >= lo; --p)
    {
        const int y = (hi - p) * rowH;
        const bool blk = (1 << (p % 12)) & 0b010101001010;
        g.setColour (blk ? Colour (0xff1a1d22) : Colour (0xffd9dde3)); g.fillRect (viewX, y, keyW, rowH - 1);
        if (p % 12 == 0) { g.setColour (Colour (0xff222222)); g.setFont (10.0f); g.drawText (String (names[0]) + String (p / 12 - 1), viewX + 3, y, keyW - 4, rowH, Justification::centredLeft); }
    }
}

void PianoRoll::mouseDown (const MouseEvent& e)
{
    if (! isPositiveAndBelow (track, MaxTracks) || e.x < viewX + keyW) return;
    const int s = (e.x - keyW) / colW, p = hi - e.y / rowH;
    if (s >= mc.proj.bars * mc.proj.stepsPerBar() || p < lo) return;
    auto list = std::make_shared<NoteList> (*mc.proj.tracks[(size_t) track].notes);
    for (size_t i = 0; i < list->size(); ++i)
    {
        auto& n = (*list)[i];
        if (n.pitch == p && s >= n.step && s < n.step + n.len)
        {
            list->erase (list->begin() + (long) i);
            mc.eng.setNotes (track, list);
            dragIdx = -1; repaint(); mc.refreshAll();
            return;
        }
    }
    list->push_back ({ s, noteLen, p, 0.8f });
    dragIdx = (int) list->size() - 1; dragStep = s;
    mc.eng.setNotes (track, list);
    mc.eng.previewNote (p, true);
    Timer::callAfterDelay (220, [this, p] { mc.eng.previewNote (p, false); });
    repaint();
}

void PianoRoll::mouseDrag (const MouseEvent& e)
{
    if (dragIdx < 0) return;
    auto list = std::make_shared<NoteList> (*mc.proj.tracks[(size_t) track].notes);
    if (dragIdx >= (int) list->size()) return;
    const int l = jmax (1, (e.x - keyW) / colW - dragStep + 1);
    if ((*list)[(size_t) dragIdx].len == l) return;
    (*list)[(size_t) dragIdx].len = l;
    mc.eng.setNotes (track, list);
    repaint();
}
void PianoRoll::mouseUp (const MouseEvent&) { if (dragIdx >= 0) mc.refreshAll(); dragIdx = -1; }

//==============================================================================
// InstPanel
InstPanel::InstPanel (MainComponent& m) : roll (m), mc (m)
{
    vp.setViewedComponent (&roll, false);
    vp.setScrollBarsShown (true, true);
    addAndMakeVisible (vp);
    head.setFont (Font (FontOptions (15.0f, Font::bold)));
    addAndMakeVisible (head);
    wave.addItemList ({ K ("톱니파"), K ("사각파"), K ("삼각파"), K ("사인파") }, 1);
    wave.onChange = [this] { if (roll.track >= 0) mc.proj.tracks[(size_t) roll.track].syn[synWave] = (float) (wave.getSelectedId() - 1); };
    addAndMakeVisible (wave);
    len.addItemList ({ K ("16분"), K ("8분"), K ("4분"), K ("2분"), K ("온음표") }, 1);
    len.setSelectedId (2, dontSendNotification);
    len.onChange = [this] { const int v[] = { 1, 2, 4, 8, 16 }; roll.noteLen = v[len.getSelectedId() - 1]; };
    addAndMakeVisible (len);
    for (int i = 0; i < 5; ++i)
    {
        const int pid = i + 1;
        knobs[i].setSliderStyle (Slider::LinearHorizontal);
        knobs[i].setTextBoxStyle (Slider::TextBoxRight, false, 54, 18);
        knobs[i].setRange (synInfo[pid].mn, synInfo[pid].mx, synInfo[pid].step);
        if (pid == synCutoff) knobs[i].setSkewFactorFromMidPoint (1200);
        if (pid == synAttack || pid == synRelease) knobs[i].setSkewFactorFromMidPoint (0.15);
        knobs[i].onValueChange = [this, i, pid] { if (roll.track >= 0) mc.proj.tracks[(size_t) roll.track].syn[(size_t) pid] = (float) knobs[i].getValue(); };
        knobL[i].setText (K (synInfo[pid].label), dontSendNotification);
        knobL[i].setColour (Label::textColourId, Col::dim);
        addAndMakeVisible (knobs[i]); addAndMakeVisible (knobL[i]);
    }
    styleButton (clear);
    clear.onClick = [this] { if (roll.track >= 0) { mc.eng.setNotes (roll.track, std::make_shared<NoteList>()); roll.repaint(); mc.refreshAll(); } };
    addAndMakeVisible (clear);
}

void InstPanel::rebuild (int t)
{
    int target = -1;
    if (isPositiveAndBelow (t, MaxTracks) && mc.proj.tracks[(size_t) t].type == TrackType::inst) target = t;
    else for (int i : mc.rows()) if (mc.proj.tracks[(size_t) i].type == TrackType::inst) { target = i; break; }
    roll.track = target;
    const bool has = target >= 0;
    for (auto* c : std::initializer_list<Component*> { &vp, &wave, &len, &clear }) c->setVisible (has);
    for (int i = 0; i < 5; ++i) { knobs[i].setVisible (has); knobL[i].setVisible (has); }
    if (! has) { head.setText (K ("악기 트랙이 없어요. 위의 + 악기로 추가하세요"), dontSendNotification); return; }
    auto& tr = mc.proj.tracks[(size_t) target];
    head.setText (tr.name + K ("  · 빈칸 클릭: 노트 추가 (드래그로 길이) · 노트 클릭: 삭제"), dontSendNotification);
    wave.setSelectedId ((int) tr.s (synWave) + 1, dontSendNotification);
    for (int i = 0; i < 5; ++i) knobs[i].setValue (tr.s (i + 1), dontSendNotification);
    roll.updateSize();
    roll.repaint();
}

void InstPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    head.setBounds (r.removeFromTop (22));
    auto bar = r.removeFromTop (28);
    wave.setBounds (bar.removeFromLeft (90)); bar.removeFromLeft (8);
    for (int i = 0; i < 5; ++i) { knobL[i].setBounds (bar.removeFromLeft (i == 4 ? 46 : 62)); knobs[i].setBounds (bar.removeFromLeft (i == 4 ? 110 : 150)); bar.removeFromLeft (6); }
    len.setBounds (bar.removeFromLeft (80)); bar.removeFromLeft (6);
    clear.setBounds (bar.removeFromLeft (130));
    r.removeFromTop (6);
    vp.setBounds (r);
    if (! vp.getViewPosition().y) vp.setViewPosition (0, (PianoRoll::hi - 60) * PianoRoll::rowH);
}

//==============================================================================
// InputPanel
InputPanel::InputPanel (MainComponent& m) : mc (m)
{
    styleButton (settings);
    settings.onClick = [this] { mc.openAudioSettings(); };
    head.setFont (Font (FontOptions (15.0f, Font::bold)));
    input.onChange = [this] { if (track >= 0) mc.proj.tracks[(size_t) track].inCh = input.getSelectedId() == 1 ? -1 : input.getSelectedId() - 2; mc.refreshAll(); };
    gain.setSliderStyle (Slider::LinearHorizontal);
    gain.setTextBoxStyle (Slider::TextBoxRight, false, 64, 18);
    gain.setRange (-12, 24, 0.5); gain.setTextValueSuffix (" dB");
    gain.onValueChange = [this] { if (track >= 0) mc.proj.tracks[(size_t) track].inGainDb = (float) gain.getValue(); };
    gainL.setText (K ("입력 게인"), dontSendNotification);
    monitor.setToggleState (true, dontSendNotification);
    monitor.onClick = [this] { mc.eng.monitorOn = monitor.getToggleState(); };
    offset.setSliderStyle (Slider::LinearHorizontal);
    offset.setTextBoxStyle (Slider::TextBoxRight, false, 64, 18);
    offset.setRange (-100, 200, 1); offset.setTextValueSuffix (" ms");
    offset.onValueChange = [this] { mc.eng.userOffsetMs = (int) offset.getValue(); };
    offL.setText (K ("녹음 위치 추가 보정"), dontSendNotification);
    help.setText (K ("녹음한 소리가 박자보다 늦게 찍히면 보정값을 올리고, 빠르면 내리세요. 입력 장치는 오디오 장치 설정에서 ASIO 드라이버를 고르세요."), dontSendNotification);
    help.setColour (Label::textColourId, Col::dim);
    latency.setColour (Label::textColourId, Col::dim);
    midiInfo.setColour (Label::textColourId, Col::dim);
    for (auto* c : std::initializer_list<Component*> { &settings, &head, &input, &gain, &gainL, &monitor, &offset, &offL, &help, &meter, &tuner, &latency, &midiInfo })
        addAndMakeVisible (c);
}

void InputPanel::restoreFromEngine()
{
    monitor.setToggleState (mc.eng.monitorOn, dontSendNotification);
    offset.setValue (mc.eng.userOffsetMs.load(), dontSendNotification);
}

void InputPanel::rebuild (int t)
{
    int target = -1;
    if (isPositiveAndBelow (t, MaxTracks) && mc.proj.tracks[(size_t) t].type == TrackType::audio) target = t;
    else for (int i : mc.rows()) if (mc.proj.tracks[(size_t) i].type == TrackType::audio && mc.proj.tracks[(size_t) i].arm) { target = i; break; }
    track = target;
    mc.eng.tunerTrack = target;
    input.setVisible (target >= 0); gain.setVisible (target >= 0);
    if (target < 0) { head.setText (K ("오디오 트랙을 선택하세요"), dontSendNotification); return; }
    auto& tr = mc.proj.tracks[(size_t) target];
    head.setText (tr.name + K (" 트랙 입력"), dontSendNotification);
    mc.fillInputChoices (input, target);
    gain.setValue (tr.inGainDb, dontSendNotification);
}

void InputPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    auto left = r.removeFromLeft (jmin (520, r.getWidth() / 2));
    r.removeFromLeft (12);
    settings.setBounds (left.removeFromTop (34).removeFromLeft (240));
    left.removeFromTop (6);
    latency.setBounds (left.removeFromTop (20));
    left.removeFromTop (6);
    head.setBounds (left.removeFromTop (22));
    input.setBounds (left.removeFromTop (28).removeFromLeft (320));
    left.removeFromTop (4);
    auto g = left.removeFromTop (24); gainL.setBounds (g.removeFromLeft (110)); gain.setBounds (g);
    left.removeFromTop (4);
    meter.setBounds (left.removeFromTop (14));
    left.removeFromTop (6);
    monitor.setBounds (left.removeFromTop (24));
    auto o = left.removeFromTop (24); offL.setBounds (o.removeFromLeft (130)); offset.setBounds (o);
    help.setBounds (left.removeFromTop (40));
    tuner.setBounds (r.removeFromTop (jmin (150, r.getHeight() - 60)));
    r.removeFromTop (8);
    midiInfo.setBounds (r);
}

//==============================================================================
// MainComponent
MainComponent::MainComponent (AudioDeviceManager& d, Project& p, Engine& e, PropertiesFile& st) : dm (d), proj (p), eng (e), settings (st)
{
    for (auto* b : { &home, &play, &stopB, &recB, &addAudio, &addInst, &addDrum, &zOut, &zIn, &audioSet, &exportB, &saveB, &saveAsB, &loadB }) { styleButton (*b); addAndMakeVisible (*b); }
    for (auto* b : { &loop, &metro, &count }) { styleButton (*b, true); addAndMakeVisible (*b); }
    recB.setColour (TextButton::buttonOnColourId, Col::rec);
    loop.setToggleState (proj.loop, dontSendNotification);
    metro.setToggleState (proj.metro, dontSendNotification);
    count.setToggleState (proj.countIn, dontSendNotification);
    loop.onClick = [this] { proj.loop = loop.getToggleState(); timeline.repaint(); };
    metro.onClick = [this] { proj.metro = metro.getToggleState(); };
    count.onClick = [this] { proj.countIn = count.getToggleState(); };
    home.onClick = [this] { eng.locate (0); };
    play.onClick = [this] { if (eng.isPlaying()) { if (eng.stop()) timeline.repaint(); } else playPressed (false); };
    stopB.onClick = [this] { if (eng.stop()) timeline.repaint(); };
    recB.onClick = [this] { if (eng.isPlaying()) { if (eng.stop()) timeline.repaint(); } else playPressed (true); };
    addAudio.onClick = [this] { addTrack (TrackType::audio); };
    addInst.onClick = [this] { addTrack (TrackType::inst); };
    addDrum.onClick = [this] { addTrack (TrackType::drum); };
    zIn.onClick = [this] { timeline.pxPerBar = jmin (900.0f, timeline.pxPerBar * 1.4f); timeline.updateSize(); timeline.repaint(); };
    zOut.onClick = [this] { timeline.pxPerBar = jmax (20.0f, timeline.pxPerBar / 1.4f); timeline.updateSize(); timeline.repaint(); };
    audioSet.onClick = [this] { openAudioSettings(); };
    exportB.onClick = [this] { exportWav(); };
    saveB.onClick = [this] { saveProject (false); };
    saveAsB.onClick = [this] { saveProject (true); };
    loadB.onClick = [this] { loadProject(); };

    lcd.setFont (Font (FontOptions (Font::getDefaultMonospacedFontName(), 20.0f, Font::bold)));
    lcd.setColour (Label::textColourId, Col::ac);
    lcd.setColour (Label::backgroundColourId, Colours::black);
    lcd.setJustificationType (Justification::centred);
    addAndMakeVisible (lcd);

    for (auto* s : { &bpm, &bars })
    {
        s->setSliderStyle (Slider::IncDecButtons);
        s->setTextBoxStyle (Slider::TextBoxLeft, false, 48, 26);
        s->setWantsKeyboardFocus (false);
        addAndMakeVisible (*s);
    }
    bpm.setRange (40, 260, 1); bpm.setValue (proj.bpm, dontSendNotification);
    bpm.onValueChange = [this] { if (eng.isPlaying()) eng.stop(); proj.bpm = bpm.getValue(); refreshAll(); instP.roll.repaint(); };
    bars.setRange (1, MaxBars, 1); bars.setValue (proj.bars, dontSendNotification);
    {
        const StringArray sigs { "4/4", "3/4", "2/4", "5/4", "6/4", "7/4", "3/8", "5/8", "6/8", "7/8", "9/8", "12/8" };
        for (int i = 0; i < sigs.size(); ++i) sig.addItem (sigs[i], i + 1);
        sig.setTooltip (K ("박자표"));
        sig.setWantsKeyboardFocus (false);
        sig.onChange = [this]
        {
            const auto t = sig.getText();
            const int num = t.upToFirstOccurrenceOf ("/", false, false).getIntValue(), den = t.fromFirstOccurrenceOf ("/", false, false).getIntValue();
            if (num <= 0 || (den != 4 && den != 8) || (num == proj.sigNum && den == proj.sigDen)) return;
            if (eng.isPlaying()) eng.stop();
            { const SpinLock::ScopedLockType sl (proj.lock); proj.sigNum = num; proj.sigDen = den; }
            eng.locate (0);
            refreshAll(); drumP.repaint(); instP.roll.updateSize(); instP.roll.repaint();
            status.setText (K ("박자표: ") + t, dontSendNotification);
        };
        addAndMakeVisible (sig);
    }
    bars.onValueChange = [this] { setBars ((int) bars.getValue()); };
    bpmL.setText ("BPM", dontSendNotification); barsL.setText (K ("마디"), dontSendNotification); masterL.setText (K ("마스터"), dontSendNotification);
    for (auto* l : { &bpmL, &barsL, &masterL }) { l->setColour (Label::textColourId, Col::dim); addAndMakeVisible (l); }
    master.setSliderStyle (Slider::LinearHorizontal);
    master.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    master.setRange (0, 1.2, 0.01); master.setValue (proj.master, dontSendNotification);
    master.onValueChange = [this] { proj.master = (float) master.getValue(); };
    addAndMakeVisible (master);
    addAndMakeVisible (mMeter);
    status.setColour (Label::textColourId, Col::dim);
    status.setJustificationType (Justification::centredRight);
    addAndMakeVisible (status);

    hView.setViewedComponent (&timeline, false);
    hView.setScrollBarsShown (false, true);
    arrange.addAndMakeVisible (headerCol);
    arrange.addAndMakeVisible (hView);
    vView.setViewedComponent (&arrange, false);
    vView.setScrollBarsShown (true, false);
    addAndMakeVisible (vView);

    tabs.setTabBarDepth (32);
    tabs.addTab (K ("이펙터"), Col::p1, &fxP, false);
    tabs.addTab (K ("드럼 머신"), Col::p1, &drumP, false);
    tabs.addTab (K ("악기 · 피아노 롤"), Col::p1, &instP, false);
    tabs.addTab (K ("입력 · 튜너"), Col::p1, &inputP, false);
    addAndMakeVisible (tabs);

    eng.onClipsChanged = [this] (int t) { MessageManager::callAsync ([this, t] { clipsChanged (t); }); };
    dm.addChangeListener (this);
    changeListenerCallback (nullptr);

    rebuildTracks();
    for (int i : rows()) if (proj.tracks[(size_t) i].type == TrackType::audio) { select (i); break; }
    syncSigCombo();
    // 저장된 환경 설정 복원
    eng.monitorOn = settings.getBoolValue ("monitor", true);
    eng.userOffsetMs = settings.getIntValue ("offsetMs", 0);
    timeline.pxPerBar = (float) settings.getDoubleValue ("zoom", 140.0);
    inputP.restoreFromEngine();

    // 켤 때는 항상 새 곡으로 시작 (이전 작업은 '열기'로)
    savedHash = projectHash();

    setWantsKeyboardFocus (true);
    setSize (1400, 900);
    startTimerHz (30);
}

MainComponent::~MainComponent() { dm.removeChangeListener (this); }

void MainComponent::changeListenerCallback (ChangeBroadcaster* src)
{
    if (src != nullptr)
        if (auto xml = dm.createStateXml()) { settings.setValue ("audio", xml.get()); settings.saveIfNeeded(); }
    String s;
    if (auto* d = dm.getCurrentAudioDevice())
    {
        const double rate = d->getCurrentSampleRate();
        const int lat = d->getInputLatencyInSamples() + d->getOutputLatencyInSamples();
        s << d->getTypeName() << " | " << d->getName() << " | " << String (rate, 0) << " Hz | " << K ("버퍼 ") << d->getCurrentBufferSizeSamples()
          << K (" | 왕복 지연 ") << String (lat * 1000.0 / rate, 1) << " ms";
        if (d->getTypeName() != "ASIO") s << K ("  (ASIO 드라이버를 고르면 지연이 가장 짧아요)");
    }
    else s = K ("오디오 장치가 꺼져 있어요. 오디오 장치 설정에서 고르세요");
    inputP.latency.setText (s, dontSendNotification);
    StringArray midiNames;
    for (auto& m : MidiInput::getAvailableDevices()) if (dm.isMidiInputDeviceEnabled (m.identifier)) midiNames.add (m.name);
    inputP.midiInfo.setText (midiNames.isEmpty() ? K ("MIDI 키보드: 연결된 장치 없음 (꽂은 뒤 프로그램을 다시 켜세요)")
                                                 : K ("MIDI 키보드: ") + midiNames.joinIntoString (", ") + K (" · 선택한 악기 트랙을 연주해요"),
                             dontSendNotification);
    if (sel >= 0) inputP.rebuild (sel);
    for (auto* h : headers) if (proj.tracks[(size_t) h->idx].type == TrackType::audio) h->refresh();
    rebuildTracks();
}

void MainComponent::fillInputChoices (ComboBox& c, int track)
{
    c.clear (dontSendNotification);
    c.addItem (K ("IN 1 + 2 (섞기)"), 1);
    if (auto* d = dm.getCurrentAudioDevice())
    {
        const auto names = d->getInputChannelNames();
        const auto active = d->getActiveInputChannels();
        int k = 0;
        for (int i = 0; i < names.size(); ++i)
            if (active[i]) c.addItem ("IN " + String (i + 1) + ": " + names[i], 2 + k++);
    }
    else c.addItem ("IN 1", 2);
    const int ch = proj.tracks[(size_t) track].inCh;
    c.setSelectedId (ch < 0 ? 1 : ch + 2, dontSendNotification);
}

namespace
{
    // JUCE 기본 설정 화면 + 테스트 버튼을 듣기 좋은 차임으로 바꿈
    struct AudioSettingsPanel : Component, Timer
    {
        AudioSettingsPanel (AudioDeviceManager& d, Engine& e) : sel (d, 1, 8, 2, 2, true, false, false, false), eng (e)
        {
            addAndMakeVisible (sel);
            hook();
            startTimer (300);
        }
        void resized() override { sel.setBounds (getLocalBounds()); }
        void timerCallback() override { hook(); }
        void hook() { hookIn (sel); }
        void hookIn (Component& c)
        {
            for (auto* ch : c.getChildren())
            {
                if (auto* b = dynamic_cast<TextButton*> (ch))
                    if (b->getButtonText() == "Test" || b->getButtonText() == K ("테스트 소리"))
                    {
                        if (b->getButtonText() != K ("테스트 소리")) { b->setButtonText (K ("테스트 소리")); b->changeWidthToFitText(); }
                        b->onClick = [this] { eng.chimeRequest = true; };
                    }
                hookIn (*ch);
            }
        }
        AudioDeviceSelectorComponent sel;
        Engine& eng;
    };
}

void MainComponent::openAudioSettings()
{
    auto* sc = new AudioSettingsPanel (dm, eng);
    sc->setSize (560, 520);
    DialogWindow::LaunchOptions o;
    o.content.setOwned (sc);
    o.dialogTitle = K ("오디오 장치 설정");
    o.dialogBackgroundColour = Col::p1;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = true;
    o.launchAsync();
}

void MainComponent::select (int t)
{
    if (! isPositiveAndBelow (t, MaxTracks) || ! proj.tracks[(size_t) t].active) return;
    const bool changed = sel != t;
    sel = t;
    if (proj.tracks[(size_t) t].type == TrackType::inst) eng.midiTarget = t;
    else if (eng.midiTarget < 0 || ! proj.tracks[(size_t) eng.midiTarget.load()].active)
        for (int i : rows()) if (proj.tracks[(size_t) i].type == TrackType::inst) { eng.midiTarget = i; break; }
    if (changed)
    {
        fxP.rebuild (t);
        instP.rebuild (t);
        inputP.rebuild (t);
        for (auto* h : headers) h->repaint();
        timeline.repaint();
    }
}

void MainComponent::rebuildTracks()
{
    headers.clear();
    for (int i : rows())
    {
        auto* h = headers.add (new TrackHeader (*this, i));
        headerCol.addAndMakeVisible (h);
    }
    timeline.updateSize();
    resized();
    timeline.repaint();
}

void MainComponent::addTrack (TrackType type)
{
    if (type == TrackType::drum)
        for (int i : rows()) if (proj.tracks[(size_t) i].type == TrackType::drum) { status.setText (K ("드럼 트랙은 하나만 만들 수 있어요"), dontSendNotification); return; }
    int n = 1;
    for (int i : rows()) if (proj.tracks[(size_t) i].type == type) ++n;
    int t;
    {
        const SpinLock::ScopedLockType sl (proj.lock);
        t = proj.addTrack (type, (type == TrackType::audio ? K ("오디오 ") : type == TrackType::inst ? K ("악기 ") : K ("드럼 ")) + String (n));
    }
    if (t < 0) { status.setText (K ("트랙은 최대 16개까지예요"), dontSendNotification); return; }
    if (type == TrackType::drum) applyPreset (proj.tracks[(size_t) t].fx, 7);
    rebuildTracks();
    sel = -1; select (t);
    showTab (type == TrackType::drum ? 1 : type == TrackType::inst ? 2 : 0);
}

void MainComponent::deleteTrack (int t)
{
    if (eng.isPlaying()) eng.stop();
    std::shared_ptr<ClipList> oldClips; std::shared_ptr<NoteList> oldNotes;
    {
        const SpinLock::ScopedLockType sl (proj.lock);
        auto& tr = proj.tracks[(size_t) t];
        tr.active = false; tr.arm = false;
        oldClips = std::exchange (tr.clips, std::make_shared<ClipList>());
        oldNotes = std::exchange (tr.notes, std::make_shared<NoteList>());
    }
    if (selClipTrack == t) selClipTrack = -1;
    const int was = sel; sel = -1;
    MessageManager::callAsync ([this, was, t]
    {
        rebuildTracks();
        const auto r = rows();
        if (! r.empty()) select (was == t ? r.front() : was);
    });
}

void MainComponent::setBars (int n)
{
    if (eng.isPlaying()) eng.stop();
    { const SpinLock::ScopedLockType sl (proj.lock); proj.bars = n; }
    bars.setValue (n, dontSendNotification);
    refreshAll();
    instP.roll.updateSize();
}

void MainComponent::playPressed (bool record)
{
    if (record)
    {
        bool any = false;
        for (int i : rows()) if (proj.tracks[(size_t) i].arm) any = true;
        if (! any) { status.setText (K ("녹음하려면 트랙의 ● 버튼으로 녹음 대기를 걸어 주세요"), dontSendNotification); return; }
        if (dm.getCurrentAudioDevice() == nullptr) { status.setText (K ("오디오 장치를 먼저 설정해 주세요"), dontSendNotification); openAudioSettings(); return; }
    }
    eng.play (record);
    status.setText (record ? K ("녹음 중...") : String(), dontSendNotification);
}

bool MainComponent::keyPressed (const KeyPress& k)
{
    if (k == KeyPress::spaceKey) { play.triggerClick(); return true; }
    if (k.getTextCharacter() == 'r' || k.getTextCharacter() == 'R') { recB.triggerClick(); return true; }
    if (k == KeyPress::homeKey) { eng.locate (0); return true; }
    if ((k == KeyPress::deleteKey || k == KeyPress::backspaceKey) && selClipTrack >= 0)
    {
        auto list = std::make_shared<ClipList> (*proj.tracks[(size_t) selClipTrack].clips);
        if (selClipIdx < list->size()) { list->erase (list->begin() + (long) selClipIdx); eng.setClips (selClipTrack, list); }
        selClipTrack = -1;
        timeline.repaint();
        status.setText (K ("클립을 지웠어요"), dontSendNotification);
        return true;
    }
    return false;
}

void MainComponent::paint (Graphics& g)
{
    g.fillAll (Col::bg);
    g.setColour (Col::p1); g.fillRect (getLocalBounds().removeFromTop (88));
    g.setColour (Col::ink); g.setFont (Font (FontOptions (19.0f, Font::bold)));
    g.drawText ("RiffStudio", 12, 8, 120, 34, Justification::centredLeft);
}

void MainComponent::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (88).reduced (10, 6);
    auto r1 = top.removeFromTop (36);
    r1.removeFromLeft (124);
    for (auto* b : { &home, &play, &stopB, &recB }) { b->setBounds (r1.removeFromLeft (b == &home ? 52 : 80)); r1.removeFromLeft (4); }
    r1.removeFromLeft (8);
    lcd.setBounds (r1.removeFromLeft (200)); r1.removeFromLeft (10);
    bpmL.setBounds (r1.removeFromLeft (38)); bpm.setBounds (r1.removeFromLeft (100)); r1.removeFromLeft (6);
    barsL.setBounds (r1.removeFromLeft (36)); bars.setBounds (r1.removeFromLeft (100)); r1.removeFromLeft (6);
    sig.setBounds (r1.removeFromLeft (70)); r1.removeFromLeft (8);
    for (auto* b : { &loop, &metro, &count }) { b->setBounds (r1.removeFromLeft (b == &loop ? 52 : 80)); r1.removeFromLeft (4); }
    r1.removeFromLeft (8);
    masterL.setBounds (r1.removeFromLeft (48)); master.setBounds (r1.removeFromLeft (100)); r1.removeFromLeft (4);
    mMeter.setBounds (r1.removeFromLeft (jmin (100, r1.getWidth())).withSizeKeepingCentre (jmin (100, r1.getWidth()), 12));
    top.removeFromTop (6);
    auto r2 = top;
    for (auto* b : { &addAudio, &addInst, &addDrum, &zOut, &zIn, &audioSet, &exportB, &saveB, &saveAsB, &loadB })
    {
        b->setBounds (r2.removeFromLeft (b == &zOut || b == &zIn ? 32 : b == &exportB ? 110 : b == &audioSet || b == &saveAsB ? 100 : 70));
        r2.removeFromLeft (b == &addDrum || b == &zIn ? 14 : 4);
    }
    status.setBounds (r2);

    tabs.setBounds (r.removeFromBottom (jmin (360, getHeight() / 2 - 40)));
    vView.setBounds (r);
    const int hw = 270;
    const int contentH = jmax (r.getHeight(), timeline.getHeight());
    arrange.setSize (r.getWidth() - vView.getScrollBarThickness(), contentH);
    headerCol.setBounds (0, 0, hw, contentH);
    int y = Timeline::rulerH;
    for (auto* h : headers) { h->setBounds (0, y, hw, Timeline::rowH); y += Timeline::rowH; }
    hView.setBounds (hw, 0, arrange.getWidth() - hw, contentH);
}

void MainComponent::timerCallback()
{
    const int64 pos = eng.position();
    const double sps = samplesPerStep();
    const double rate = sr();

    if (eng.checkReachedEnd()) { eng.stop(); timeline.repaint(); status.setText ({}, dontSendNotification); }
    eng.pollMidiEvents();
    if (eng.serviceRecording())
    {
        bars.setValue (proj.bars, dontSendNotification);
        refreshAll();
        instP.roll.updateSize();
    }

    if (pos < 0) lcd.setText (K ("카운트인 ") + String ((int) std::ceil ((double) -pos / (sps * 4))), dontSendNotification);
    else
    {
        const int64 st = (int64) ((double) pos / sps);
        const double sec = (double) pos / rate;
        const int spb = proj.stepsPerBar(), spbeat = proj.stepsPerBeat();
        lcd.setText (String (st / spb + 1).paddedLeft ('0', 3) + "." + String (st % spb / spbeat + 1) + "." + String (st % spbeat + 1)
                     + "  " + String ((int) sec / 60) + ":" + String (std::fmod (sec, 60.0), 1).paddedLeft ('0', 4), dontSendNotification);
    }

    const bool playing = eng.isPlaying();
    play.setToggleState (playing && ! eng.isRecording(), dontSendNotification);
    play.setButtonText (playing ? K ("❚❚ 정지") : K ("▶ 재생"));
    recB.setToggleState (eng.isRecording(), dontSendNotification);
    if (wasPlaying && ! playing) status.setText ({}, dontSendNotification);
    wasPlaying = playing;

    // 플레이헤드
    const int x = (int) ((double) jmax ((int64) 0, pos) * timeline.pxPerBar / (sps * proj.stepsPerBar()));
    if (x != timeline.playheadX)
    {
        timeline.repaint (timeline.playheadX - 2, 0, 6, timeline.getHeight());
        timeline.playheadX = x;
        timeline.repaint (x - 2, 0, 6, timeline.getHeight());
        if (playing)
        {
            const auto vp = hView.getViewPosition();
            if (x > vp.x + hView.getWidth() - 60 || x < vp.x) hView.setViewPosition (jmax (0, x - 60), vp.y);
        }
    }
    const int rx = (int) ((double) jmax ((int64) 0, pos) / sps * PianoRoll::colW);
    if (rx != instP.roll.playX && tabs.getCurrentTabIndex() == 2) { instP.roll.playX = rx; instP.roll.repaint(); }
    if (tabs.getCurrentTabIndex() == 1)
    {
        int s = -1;
        if (playing && pos >= 0) s = (int) ((int64) ((double) pos / sps) % proj.stepsPerBar());
        drumP.setPlayStep (s);
    }

    mMeter.setLevel (eng.outPeak);
    for (auto* h : headers) if (h->inMeter.isVisible()) h->inMeter.setLevel (eng.trackInPeak[(size_t) h->idx]);
    if (eng.isRecording())
    {
        timeline.repaint();
        if (recB.getButtonText() != K ("● 녹음 중")) recB.setButtonText (K ("● 녹음 중"));
    }
    else if (recB.getButtonText() != K ("● 녹음")) recB.setButtonText (K ("● 녹음"));
    inputP.meter.setLevel (eng.inPeak);

    // 튜너
    {
        std::vector<float> fresh (8192);
        const int got = eng.readTuner (fresh.data(), (int) fresh.size());
        if (got > 0)
        {
            const int N = (int) tunerBuf.size();
            if (got >= N) std::copy (fresh.begin() + (got - N), fresh.begin() + got, tunerBuf.begin());
            else { std::move (tunerBuf.begin() + got, tunerBuf.end(), tunerBuf.begin()); std::copy (fresh.begin(), fresh.begin() + got, tunerBuf.end() - got); }
        }
    }
    ++frame;
    if (frame % 15 == 0) updateTitle();
    if (frame % 3 == 0 && tabs.getCurrentTabIndex() == 3)
    {
        const auto* b = tunerBuf.data(); const int N = (int) tunerBuf.size();
        double rms = 0; for (int i = 0; i < N; ++i) rms += b[i] * b[i]; rms = std::sqrt (rms / N);
        float hz = -1;
        if (rms > 0.006)
        {
            const int maxL = (int) (rate / 60), minL = (int) (rate / 1200), W = N - maxL;
            std::vector<float> c ((size_t) maxL + 2, 0.0f);
            for (int lag = minL; lag <= maxL; ++lag)
            {
                double s = 0, e1 = 0, e2 = 0;
                for (int i = 0; i < W; i += 2) { s += b[i] * b[i + lag]; e1 += b[i] * b[i]; e2 += b[i + lag] * b[i + lag]; }
                c[(size_t) lag] = (float) (s / std::sqrt (e1 * e2 + 1e-12));
            }
            int best = -1;
            for (int lag = minL + 1; lag < maxL; ++lag)
                if (c[(size_t) lag] > 0.9f && c[(size_t) lag] >= c[(size_t) lag - 1] && c[(size_t) lag] >= c[(size_t) lag + 1]) { best = lag; break; }
            if (best > 0)
            {
                const float a = c[(size_t) best - 1], m = c[(size_t) best], z = c[(size_t) best + 1];
                const float den = a - 2 * m + z;
                const float shift = std::abs (den) > 1e-9f ? 0.5f * (a - z) / den : 0.0f;
                hz = (float) (rate / (best + shift));
            }
        }
        if (hz > 0) inputP.tuner.set (hz);
    }
}

//==============================================================================
// 내보내기 · 저장 · 불러오기
bool writeWav (const File& f, const AudioBuffer<float>& b, double rate, int bits)
{
    f.deleteFile();
    auto fos = std::make_unique<FileOutputStream> (f);
    if (! fos->openedOk()) return false;
    std::unique_ptr<OutputStream> os (fos.release());
    WavAudioFormat wav;
    auto opts = AudioFormatWriterOptions{}.withSampleRate (rate).withNumChannels (b.getNumChannels()).withBitsPerSample (bits);
    if (bits == 32) opts = opts.withSampleFormat (AudioFormatWriterOptions::SampleFormat::floatingPoint);
    auto w = wav.createWriterFor (os, opts);
    if (w == nullptr) return false;
    const bool ok = w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    w.reset();   // 파일 닫기 (헤더 길이 기록)
    return ok && f.getSize() > 44;
}

AudioBuffer<float> renderMixdown (Project& proj, double rate)
{
    const int block = 512;
    Renderer r (proj, false);
    r.prepare (rate, block);
    r.recordMode = true;
    r.locate (0);
    r.playing = true;
    const int64 total = proj.songLength (rate) + (int64) (rate * 3);
    AudioBuffer<float> out (2, (int) total), tmp (2, block);
    std::vector<int64> posTmp ((size_t) block);
    for (int64 done = 0; done < total; done += block)
    {
        const int n = (int) jmin ((int64) block, total - done);
        r.process (tmp, n, nullptr, posTmp.data());
        out.copyFrom (0, (int) done, tmp, 0, 0, n);
        out.copyFrom (1, (int) done, tmp, 1, 0, n);
    }
    return out;
}

void MainComponent::exportWav()
{
    if (eng.isPlaying()) eng.stop();
    const String name = projectFile != File() ? projectFile.getFileNameWithoutExtension() : K ("믹스다운");
    chooser = std::make_unique<FileChooser> (K ("WAV로 내보내기 (파일 이름을 정하세요)"), lastFolder().getChildFile (name + ".wav"), "*.wav");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
        [this] (const FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == File()) return;
            f = f.withFileExtension ("wav");
            const double rate = sr() > 0 ? sr() : 48000.0;
            auto mix = renderMixdown (proj, rate);
            // 혹시 모를 NaN/Inf 제거 + 최대 레벨 측정
            float peak = 0;
            for (int c = 0; c < mix.getNumChannels(); ++c)
            {
                auto* d = mix.getWritePointer (c);
                for (int i = 0; i < mix.getNumSamples(); ++i)
                {
                    if (! std::isfinite (d[i])) d[i] = 0;
                    peak = jmax (peak, std::abs (d[i]));
                }
            }
            if (! writeWav (f, mix, rate, 16))
            {
                AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, K ("내보내기 실패"), K ("파일을 쓸 수 없어요: ") + f.getFullPathName());
                return;
            }
            settings.setValue ("lastFolder", f.getParentDirectory().getFullPathName());
            const String len = String (mix.getNumSamples() / rate, 1) + K ("초");
            if (peak < 1.0e-4f)
                AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, K ("소리가 없는 파일이에요"),
                                                  K ("내보낸 곡에 소리가 없어요. 트랙이 모두 뮤트돼 있거나, 솔로가 빈 트랙에 걸려 있거나, 녹음이 비어 있는지 확인하세요.\n") + f.getFullPathName());
            else
                status.setText (K ("내보내기 완료: ") + f.getFileName() + " (" + len + K (", 최대 ") + String (Decibels::gainToDecibels (peak), 1) + " dB)", dontSendNotification);
        });
}

var MainComponent::projectToVar() const
{
    auto* root = new DynamicObject();
    root->setProperty ("app", "riffstudio"); root->setProperty ("version", 1);
    root->setProperty ("bpm", proj.bpm.load()); root->setProperty ("bars", proj.bars.load());
    root->setProperty ("loop", proj.loop.load()); root->setProperty ("metro", proj.metro.load()); root->setProperty ("countIn", proj.countIn.load());
    root->setProperty ("master", proj.master.load()); root->setProperty ("swing", proj.swing.load());
    Array<var> pats, arr;
    for (int p = 0; p < NumPat; ++p) for (int i = 0; i < NumInst; ++i) for (int s = 0; s < MaxSteps; ++s) pats.add (proj.pat[p][i][s].load());
    root->setProperty ("stepsStored", MaxSteps); root->setProperty ("sigNum", proj.sigNum.load()); root->setProperty ("sigDen", proj.sigDen.load());
    for (int b = 0; b < MaxBars; ++b) arr.add (proj.arr[b].load());
    root->setProperty ("patterns", pats); root->setProperty ("arrangement", arr);
    Array<var> tracks;
    for (int t : rows())
    {
        auto& tr = proj.tracks[(size_t) t];
        auto* o = new DynamicObject();
        o->setProperty ("type", (int) tr.type); o->setProperty ("name", tr.name);
        o->setProperty ("vol", tr.vol.load()); o->setProperty ("pan", tr.pan.load()); o->setProperty ("mute", tr.mute.load()); o->setProperty ("solo", tr.solo.load());
        o->setProperty ("arm", tr.arm.load()); o->setProperty ("inCh", tr.inCh.load()); o->setProperty ("inGain", tr.inGainDb.load());
        auto* fx = new DynamicObject(); for (int i = 0; i < NumPrm; ++i) fx->setProperty (prmInfo[i].id, tr.fx[i]);
        o->setProperty ("fx", var (fx));
        auto* sy = new DynamicObject(); for (int i = 0; i < NumSyn; ++i) sy->setProperty (synInfo[i].id, tr.s (i));
        o->setProperty ("synth", var (sy));
        Array<var> notes; for (auto& n : *tr.notes) notes.add (Array<var> { n.step, n.len, n.pitch, n.vel });
        o->setProperty ("notes", notes);
        Array<var> clips; int ci = 0;
        for (auto& c : *tr.clips)
        {
            auto* co = new DynamicObject();
            co->setProperty ("file", "track" + String (t) + "_clip" + String (ci++) + ".wav");
            co->setProperty ("start", (int64) c.start);
            co->setProperty ("length", c.buf->getNumSamples());
            clips.add (var (co));
        }
        o->setProperty ("clips", clips);
        tracks.add (var (o));
    }
    root->setProperty ("tracks", tracks);
    return var (root);
}

// 프로젝트 = "곡이름.riff" (JSON) + 옆의 "곡이름_audio" 폴더 (녹음 WAV)
bool MainComponent::writeProject (const File& fileIn)
{
    const File file = fileIn.withFileExtension ("riff");
    const String audioName = file.getFileNameWithoutExtension() + "_audio";
    const File audioDir = file.getSiblingFile (audioName);
    auto fail = [this] (const String& why)
    {
        AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, K ("저장 실패"), why);
        status.setText (K ("저장 실패"), dontSendNotification);
        return false;
    };
    if (! audioDir.isDirectory() && ! audioDir.createDirectory()) return fail (K ("폴더를 만들 수 없어요: ") + audioDir.getFullPathName());

    auto v = projectToVar();
    if (auto* ts = v["tracks"].getArray())
    {
        int k = 0;
        for (int t : rows())
        {
            auto& tr = proj.tracks[(size_t) t];
            auto* cs = (*ts)[k++]["clips"].getArray();
            int ci = 0;
            for (auto& c : *tr.clips)
            {
                const String rel = audioName + "/track" + String (t) + "_clip" + String (ci) + ".wav";
                if (! writeWav (file.getParentDirectory().getChildFile (rel), *c.buf, sr(), 32)) return fail (K ("녹음 파일을 쓸 수 없어요: ") + rel);
                if (cs != nullptr && ci < cs->size()) (*cs)[ci].getDynamicObject()->setProperty ("file", rel);
                ++ci;
            }
        }
    }
    if (! file.replaceWithText (JSON::toString (v))) return fail (K ("프로젝트 파일을 쓸 수 없어요: ") + file.getFullPathName());
    projectFile = file;
    savedHash = projectHash();
    settings.setValue ("lastFolder", file.getParentDirectory().getFullPathName());
    settings.saveIfNeeded();
    updateTitle();
    status.setText (K ("저장 완료: ") + file.getFileName(), dontSendNotification);
    return true;
}

File MainComponent::lastFolder() const
{
    const File f (settings.getValue ("lastFolder"));
    return f.isDirectory() ? f : File::getSpecialLocation (File::userMusicDirectory);
}

void MainComponent::saveProject (bool askName, std::function<void (bool)> done)
{
    if (eng.isPlaying()) eng.stop();
    if (! askName && projectFile.existsAsFile())
    {
        const bool ok = writeProject (projectFile);
        if (done) done (ok);
        return;
    }
    const File start = projectFile != File() ? projectFile : lastFolder().getChildFile (K ("새 곡.riff"));
    chooser = std::make_unique<FileChooser> (K ("프로젝트 저장 (파일 이름을 정하세요)"), start, "*.riff");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
        [this, done] (const FileChooser& fc)
        {
            const auto f = fc.getResult();
            const bool ok = f != File() && writeProject (f);
            if (done) done (ok);
        });
}

void MainComponent::loadProject()
{
    if (eng.isPlaying()) eng.stop();
    auto open = [this]
    {
        chooser = std::make_unique<FileChooser> (K ("프로젝트 열기"), lastFolder(), "*.riff;*.json");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
            [this] (const FileChooser& fc) { const auto f = fc.getResult(); if (f != File()) loadProjectFile (f); });
    };
    if (! isDirty()) { open(); return; }
    const auto opts = MessageBoxOptions{}.withIconType (MessageBoxIconType::QuestionIcon).withTitle ("RiffStudio")
                                         .withMessage (K ("지금 곡의 바뀐 내용을 저장할까요?"))
                                         .withButton (K ("저장"), 1).withButton (K ("저장 안 함"), 2).withButton (K ("취소"), 0)
                                         .withAssociatedComponent (this);
    AlertWindow::showAsync (opts, [this, open] (int r)
    {
        if (r == 1) saveProject (false, [open] (bool ok) { if (ok) open(); });
        else if (r == 2) open();
    });
}

bool MainComponent::loadProjectFile (const File& f)
{
    auto fail = [this] (const String& why)
    {
        AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, K ("불러오기 실패"), why);
        status.setText (K ("불러오기 실패"), dontSendNotification);
        return false;
    };
    if (! f.existsAsFile()) return fail (K ("파일이 없어요: ") + f.getFullPathName());
    var v;
    const auto res = JSON::parse (f.loadFileAsString(), v);
    if (res.failed()) return fail (K ("프로젝트 파일을 읽을 수 없어요: ") + res.getErrorMessage());
    if (v["app"].toString() != "riffstudio") return fail (K ("RiffStudio 프로젝트 파일이 아니에요: ") + f.getFileName());
    int missing = 0;
    if (eng.isPlaying()) eng.stop();
    AudioFormatManager fm; fm.registerBasicFormats();
    struct Loaded { var o; std::shared_ptr<ClipList> clips; std::shared_ptr<NoteList> notes; };
    std::vector<Loaded> loaded;
    if (auto* ts = v["tracks"].getArray())
        for (auto& o : *ts)
        {
            Loaded l { o, std::make_shared<ClipList>(), std::make_shared<NoteList>() };
            if (auto* cs = o["clips"].getArray())
                for (auto& c : *cs)
                {
                    if (auto rd = std::unique_ptr<AudioFormatReader> (fm.createReaderFor (f.getParentDirectory().getChildFile (c["file"].toString()))))
                    {
                        auto buf = std::make_shared<AudioBuffer<float>> (1, (int) rd->lengthInSamples);
                        rd->read (buf.get(), 0, (int) rd->lengthInSamples, 0, true, false);
                        Clip cl; cl.buf = buf; cl.start = (int64) c["start"]; cl.computePeaks();
                        l.clips->push_back (std::move (cl));
                    }
                    else ++missing;
                }
            if (auto* ns = o["notes"].getArray())
                for (auto& n : *ns) l.notes->push_back ({ (int) n[0], (int) n[1], (int) n[2], (float) n[3] });
            loaded.push_back (std::move (l));
        }
    {
        const SpinLock::ScopedLockType sl (proj.lock);
        for (auto& t : proj.tracks) t.active = false;
        proj.bpm = (double) v["bpm"]; proj.bars = jlimit (1, MaxBars, (int) v["bars"]); proj.loop = (bool) v["loop"]; proj.metro = (bool) v["metro"];
        proj.countIn = (bool) v["countIn"]; proj.master = (float) v["master"]; proj.swing = (float) v["swing"];
        {
            const int stored = v.hasProperty ("stepsStored") ? (int) v["stepsStored"] : 16;   // 예전 파일은 16
            proj.sigNum = v.hasProperty ("sigNum") ? (int) v["sigNum"] : 4; proj.sigDen = v.hasProperty ("sigDen") ? (int) v["sigDen"] : 4;
            for (int a = 0; a < NumPat; ++a) for (int i = 0; i < NumInst; ++i) for (int s = 0; s < MaxSteps; ++s) proj.pat[a][i][s] = 0;
            if (auto* p = v["patterns"].getArray())
                for (int a = 0; a < NumPat; ++a) for (int i = 0; i < NumInst; ++i) for (int s = 0; s < jmin (stored, MaxSteps); ++s)
                    if (const int k = (a * NumInst + i) * stored + s; k < p->size()) proj.pat[a][i][s] = (float) (*p)[k];
        }
        if (auto* a = v["arrangement"].getArray()) for (int b = 0; b < jmin (MaxBars, a->size()); ++b) proj.arr[b] = (int) (*a)[b];
        for (auto& l : loaded)
        {
            const int t = proj.addTrack ((TrackType) (int) l.o["type"], l.o["name"].toString());
            if (t < 0) break;
            auto& tr = proj.tracks[(size_t) t];
            tr.vol = (float) l.o["vol"]; tr.pan = (float) l.o["pan"]; tr.mute = (bool) l.o["mute"]; tr.solo = (bool) l.o["solo"];
            tr.arm = (bool) l.o["arm"]; tr.inCh = (int) l.o["inCh"]; tr.inGainDb = (float) l.o["inGain"];
            for (int i = 0; i < NumPrm; ++i) if (l.o["fx"].hasProperty (prmInfo[i].id)) tr.fx.set (i, (float) l.o["fx"][prmInfo[i].id]);
            for (int i = 0; i < NumSyn; ++i) if (l.o["synth"].hasProperty (synInfo[i].id)) tr.syn[(size_t) i] = (float) l.o["synth"][synInfo[i].id];
            tr.clips = l.clips; tr.notes = l.notes;
        }
    }
    bpm.setValue (proj.bpm, dontSendNotification); bars.setValue (proj.bars, dontSendNotification); master.setValue (proj.master, dontSendNotification);
    syncSigCombo();
    loop.setToggleState (proj.loop, dontSendNotification); metro.setToggleState (proj.metro, dontSendNotification); count.setToggleState (proj.countIn, dontSendNotification);
    eng.locate (0);
    selClipTrack = -1; sel = -1;
    rebuildTracks();
    if (! rows().empty()) select (rows().front());
    instP.roll.updateSize();
    projectFile = f;
    savedHash = projectHash();
    settings.setValue ("lastFolder", f.getParentDirectory().getFullPathName());
    settings.saveIfNeeded();
    updateTitle();
    status.setText (K ("불러옴: ") + f.getFileName(), dontSendNotification);
    if (missing > 0)
        AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, K ("일부 녹음을 찾지 못했어요"),
                                          String (missing) + K ("개의 녹음 파일이 없어요. 프로젝트 파일 옆의 _audio 폴더를 같이 옮겼는지 확인하세요."));
    return true;
}

void MainComponent::syncSigCombo()
{
    sig.setText (String (proj.sigNum.load()) + "/" + String (proj.sigDen.load()), dontSendNotification);
}

void MainComponent::updateTitle()
{
    if (auto* w = findParentComponentOfClass<DocumentWindow>())
    {
        String t = "RiffStudio - " + (projectFile != File() ? projectFile.getFileNameWithoutExtension() : K ("새 곡"));
        if (isDirty()) t << " *";
        if (w->getName() != t) w->setName (t);
    }
}

void MainComponent::requestQuit()
{
    auto quitNow = [this]
    {
        settings.setValue ("monitor", eng.monitorOn.load());
        settings.setValue ("offsetMs", eng.userOffsetMs.load());
        settings.setValue ("zoom", timeline.pxPerBar);
        settings.saveIfNeeded();
        JUCEApplication::getInstance()->quit();
    };
    if (eng.isPlaying()) eng.stop();
    if (! isDirty()) { quitNow(); return; }
    const auto opts = MessageBoxOptions{}.withIconType (MessageBoxIconType::QuestionIcon).withTitle ("RiffStudio")
                                         .withMessage (K ("바뀐 내용을 저장할까요?"))
                                         .withButton (K ("저장"), 1).withButton (K ("저장 안 함"), 2).withButton (K ("취소"), 0)
                                         .withAssociatedComponent (this);
    AlertWindow::showAsync (opts, [this, quitNow] (int r)
    {
        if (r == 1) saveProject (false, [quitNow] (bool ok) { if (ok) quitNow(); });
        else if (r == 2) quitNow();
    });
}
