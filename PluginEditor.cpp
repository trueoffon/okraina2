#include "PluginEditor.h"
#include "BinaryData.h"

void TransparentKnobLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                                   float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                                   juce::Slider& slider)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (4.0f);
    auto centre = bounds.getCentre();
    float radius = std::min (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    bool isMaster = slider.getProperties().getWithDefault ("isMaster", false);

    if (isMaster)
    {
        float ptrLen = radius * 0.86f;
        float innerR = radius * 0.56f;
        juce::Point<float> p1 (centre.x + std::sin (angle) * innerR, centre.y - std::cos (angle) * innerR);
        juce::Point<float> p2 (centre.x + std::sin (angle) * ptrLen, centre.y - std::cos (angle) * ptrLen);

        g.setColour (juce::Colour (0x55FF7A1A));
        g.drawLine (p1.x, p1.y, p2.x, p2.y, 9.0f);
        g.setColour (juce::Colour (0xFFFF9E3B));
        g.drawLine (p1.x, p1.y, p2.x, p2.y, 3.2f);
        g.fillEllipse (p2.x - 4.0f, p2.y - 4.0f, 8.0f, 8.0f);
    }
    else
    {
        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, radius * 0.92f, radius * 0.92f, 0.0f,
                           rotaryStartAngle, angle, true);
        g.setColour (juce::Colour (0xAAFF8C24));
        g.strokePath (arc, juce::PathStrokeType (2.2f));

        float r1 = radius * 0.35f;
        float r2 = radius * 0.82f;
        g.setColour (juce::Colour (0xFFF2E8D5));
        g.drawLine (centre.x + std::sin (angle) * r1, centre.y - std::cos (angle) * r1,
                    centre.x + std::sin (angle) * r2, centre.y - std::cos (angle) * r2, 2.4f);
    }
}

OkrainaAudioProcessorEditor::OkrainaAudioProcessorEditor (OkrainaAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    bgImage = juce::ImageCache::getFromMemory (BinaryData::bg_png, BinaryData::bg_pngSize);

    setupKnob (macroKnob, juce::String::fromUTF8 ("Главная макро-ручка: плавно ведёт стерео-сдвиг и пространственную глубину от центра к максимуму с учётом фазы, тени головы и динамики."), true);
    setupKnob (headShadowKnob, juce::String::fromUTF8 ("Тень головы: имитирует акустическую тень головы слушателя, мягко окрашивая и приглушая противоположный канал."));
    setupKnob (attackKnob, juce::String::fromUTF8 ("Атака: бережёт резкие транзиенты ударов и перкуссии, раскрывая стерео-сдвиг на теле и хвосте звука."));
    setupKnob (concreteKnob, juce::String::fromUTF8 ("Бетонный колодец: подмешивает ранние отражения и объём пространства, автоматически прижимая хвост на плотных пиках."));
    setupKnob (resonanceKnob, juce::String::fromUTF8 ("Резонанс: регулирует тембральный окрас и гребенчатый характер сдвига с демпфированием лишнего звона."));
    setupKnob (tapeKnob, juce::String::fromUTF8 ("Лента: добавляет плёночную теплоту магнитной головки, инерцию переходов и мягкую компрессию."));
    setupKnob (driftKnob, juce::String::fromUTF8 ("Дрифт: задаёт плавающий кассетный дрифт (Wow & Flutter) и микро-гуляние задержек."));
    setupKnob (satKnob, juce::String::fromUTF8 ("Промзона / Сатурация: индустриальный перегруз и гармоническое насыщение с защитой от песка."));

    macroAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "macro", macroKnob);
    shadowAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "headShadow", headShadowKnob);
    attackAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "attack", attackKnob);
    concreteAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "concrete", concreteKnob);
    resAtt      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "resonance", resonanceKnob);
    tapeAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "tape", tapeKnob);
    driftAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "drift", driftKnob);
    satAtt      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "sat", satKnob);

    setupToggle (phaseRBtn, juce::String::fromUTF8 ("Фаза R: переворачивает полярность правого канала на 180 градусов."));
    setupToggle (monoBtn, juce::String::fromUTF8 ("Моно: складывает выходной сигнал в моно для быстрой проверки фазовой совместимости."));
    setupToggle (deltaBtn, juce::String::fromUTF8 ("Дельта: позволяет услышать только разницу (чистый эффект с авто-компенсацией уровня)."));
    setupToggle (clipperBtn, juce::String::fromUTF8 ("Клиппер: мягкий выходной лимитер на 0.0 dBFS для защиты от клиппинга."));

    phaseRAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.apvts, "phaseR", phaseRBtn);
    monoAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.apvts, "mono", monoBtn);
    deltaAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.apvts, "delta", deltaBtn);
    clipperAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.apvts, "clipper", clipperBtn);

    setupActionBtn (prevPresetBtn, juce::String::fromUTF8 ("Предыдущий пресет (или стрелка влево)."));
    setupActionBtn (nextPresetBtn, juce::String::fromUTF8 ("Следующий пресет (или стрелка вправо)."));
    setupActionBtn (randomBtn, juce::String::fromUTF8 ("Рандом: умная генерация фазово-согласованного Хаас-паттерна (клавиша R)."));
    setupActionBtn (mutateBtn, juce::String::fromUTF8 ("Мутация: деликатный сдвиг текущих задержек на +-20% для оживления рисунка."));
    setupActionBtn (swapBtn, juce::String::fromUTF8 ("L <-> R: мгновенно меняет левый и правый каналы местами во всех 6 шагах."));
    setupActionBtn (shiftLeftBtn, juce::String::fromUTF8 ("Сдвиг паттерна шагов влево."));
    setupActionBtn (shiftRightBtn, juce::String::fromUTF8 ("Сдвиг паттерна шагов вправо."));
    setupActionBtn (resetBtn, juce::String::fromUTF8 ("Сброс: возвращает настройки к выбранному пресету."));

    prevPresetBtn.onClick = [this]
    {
        int idx = (audioProcessor.getCurrentProgram() - 1 + audioProcessor.getNumPrograms()) % audioProcessor.getNumPrograms();
        audioProcessor.setCurrentProgram (idx);
        updatePresetLabel();
    };
    nextPresetBtn.onClick = [this]
    {
        int idx = (audioProcessor.getCurrentProgram() + 1) % audioProcessor.getNumPrograms();
        audioProcessor.setCurrentProgram (idx);
        updatePresetLabel();
    };
    randomBtn.onClick     = [this] { audioProcessor.triggerRandom(); };
    mutateBtn.onClick     = [this] { audioProcessor.triggerMutate(); };
    swapBtn.onClick       = [this] { audioProcessor.swapChannels(); };
    shiftLeftBtn.onClick  = [this] { audioProcessor.shiftPattern (-1); };
    shiftRightBtn.onClick = [this] { audioProcessor.shiftPattern (1); };
    resetBtn.onClick      = [this] { audioProcessor.resetAll(); };

    presetNameLabel.setJustificationType (juce::Justification::centredLeft);
    presetNameLabel.setColour (juce::Label::textColourId, juce::Colour (0xFFE5DFD3));
    presetNameLabel.setFont (juce::Font (13.5f, juce::Font::bold));
    presetNameLabel.setTooltip (juce::String::fromUTF8 ("Текущий пресет (правый клик — выбор по категориям)."));
    addAndMakeVisible (presetNameLabel);
    updatePresetLabel();

    for (int i = 0; i < 6; ++i)
    {
        juce::String idxStr = juce::String (i + 1);
        setupActionBtn (stepNumBtns[i], juce::String::fromUTF8 ("Шаг ") + idxStr + juce::String::fromUTF8 (": клик переключает канал (L -> R -> ВЫКЛ)."));
        setupActionBtn (stepChanBtns[i], juce::String::fromUTF8 ("Направление канала шага ") + idxStr + " (L / R / ВЫКЛ).");

        auto toggleStepChan = [this, i]
        {
            juce::String id = "stepChan" + juce::String (i + 1);
            int cur = (int) std::round (audioProcessor.apvts.getRawParameterValue (id)->load());
            int nxt = (cur + 1) % 3;
            if (auto* param = audioProcessor.apvts.getParameter (id))
                param->setValueNotifyingHost (param->convertTo0to1 ((float) nxt));
        };
        stepNumBtns[i].onClick = toggleStepChan;
        stepChanBtns[i].onClick = toggleStepChan;

        stepSliders[i].setSliderStyle (juce::Slider::LinearHorizontal);
        stepSliders[i].setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        stepSliders[i].setColour (juce::Slider::trackColourId, juce::Colour (0x00000000));
        stepSliders[i].setColour (juce::Slider::backgroundColourId, juce::Colour (0x00000000));
        stepSliders[i].setColour (juce::Slider::thumbColourId, juce::Colour (0xFFFF9E3B));
        stepSliders[i].setTooltip (juce::String::fromUTF8 ("Задержка шага ") + idxStr + juce::String::fromUTF8 (" в миллисекундах (0.0 – 35.0 мс)."));
        addAndMakeVisible (stepSliders[i]);

        stepSliderAtts[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            audioProcessor.apvts, "stepMs" + idxStr, stepSliders[i]);

        stepMsLabels[i].setJustificationType (juce::Justification::centred);
        stepMsLabels[i].setColour (juce::Label::textColourId, juce::Colour (0xFFE5DFD3));
        stepMsLabels[i].setColour (juce::Label::backgroundColourId, juce::Colour (0xCC181A1C));
        stepMsLabels[i].setFont (juce::Font (11.5f, juce::Font::bold));
        addAndMakeVisible (stepMsLabels[i]);
    }

    setWantsKeyboardFocus (true);
    setSize (1120, 630);
    startTimerHz (30);
}

OkrainaAudioProcessorEditor::~OkrainaAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void OkrainaAudioProcessorEditor::setupKnob (juce::Slider& s, const juce::String& tip, bool isMaster)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setLookAndFeel (&knobLAF);
    s.getProperties().set ("isMaster", isMaster);
    s.setDoubleClickReturnValue (true, isMaster ? 0.75 : 0.35);
    s.setPopupDisplayEnabled (true, true, this);
    s.setTooltip (tip);
    addAndMakeVisible (s);
}

void OkrainaAudioProcessorEditor::setupToggle (juce::ToggleButton& b, const juce::String& tip)
{
    b.setAlpha (0.01f);
    b.setTooltip (tip);
    addAndMakeVisible (b);
}

void OkrainaAudioProcessorEditor::setupActionBtn (juce::TextButton& b, const juce::String& tip)
{
    b.setAlpha (0.01f);
    b.setTooltip (tip);
    addAndMakeVisible (b);
}

void OkrainaAudioProcessorEditor::updatePresetLabel()
{
    presetNameLabel.setText (audioProcessor.getProgramName (audioProcessor.getCurrentProgram()), juce::dontSendNotification);
}

void OkrainaAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isRightButtonDown())
    {
        juce::PopupMenu menu;
        const auto& all = audioProcessor.getPresets();
        juce::StringArray cats { "ВИЧ-ХАУС", "БАС", "УДАРНЫЕ", "ПЭДЫ", "ИНСТРУМЕНТЫ", "ПРОМЗОНА" };
        for (const auto& c : cats)
        {
            juce::PopupMenu sub;
            juce::String catUtf8 = juce::String::fromUTF8 (c.toRawUTF8());
            for (int i = 0; i < (int) all.size(); ++i)
            {
                if (all[i].category == catUtf8)
                    sub.addItem (i + 1, all[i].name, true, i == audioProcessor.getCurrentProgram());
            }
            menu.addSubMenu (catUtf8, sub);
        }
        menu.showMenuAsync (juce::PopupMenu::Options(), [this] (int res)
        {
            if (res > 0)
            {
                audioProcessor.setCurrentProgram (res - 1);
                updatePresetLabel();
            }
        });
        return;
    }

    juce::Rectangle<int> scopeRect (64, 128, 372, 160);
    if (scopeRect.contains (e.getPosition()))
    {
        scopeMode = (scopeMode + 1) % 3;
        repaint (scopeRect);
    }
}

bool OkrainaAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::leftKey)  { prevPresetBtn.triggerClick(); return true; }
    if (key == juce::KeyPress::rightKey) { nextPresetBtn.triggerClick(); return true; }
    if (key.getTextCharacter() == 'r' || key.getTextCharacter() == 'R') { randomBtn.triggerClick(); return true; }
    if (key.getTextCharacter() == 'm' || key.getTextCharacter() == 'M') { mutateBtn.triggerClick(); return true; }
    return false;
}

void OkrainaAudioProcessorEditor::timerCallback()
{
    smoothRms  = smoothRms * 0.72f + audioProcessor.rmsLevelAtomic.load() * 0.28f;
    smoothCorr = smoothCorr * 0.80f + audioProcessor.correlationAtomic.load() * 0.20f;

    for (int i = 0; i < 6; ++i)
    {
        juce::String idxStr = juce::String (i + 1);
        float ms = audioProcessor.apvts.getRawParameterValue ("stepMs" + idxStr)->load();
        stepMsLabels[i].setText (juce::String (ms, 2) + juce::String::fromUTF8 (" мс"), juce::dontSendNotification);
    }
    repaint();
}

void OkrainaAudioProcessorEditor::paint (juce::Graphics& g)
{
    if (bgImage.isValid())
        g.drawImage (bgImage, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    else
        g.fillAll (juce::Colour (0xFF1A1C1E));

    juce::Rectangle<float> scopeArea (255.0f, 138.0f, 165.0f, 122.0f);
    g.saveState();
    g.reduceClipRegion (scopeArea.toNearestInt());

    juce::Colour waveCol = (smoothCorr > 0.25f) ? juce::Colour (0xCC9EFF4A)
                         : (smoothCorr > -0.15f ? juce::Colour (0xCCFFB33B)
                                                : juce::Colour (0xCCFF453A));
    g.setColour (waveCol);
    juce::Path scopePath;
    auto c = scopeArea.getCentre();
    float rx = scopeArea.getWidth() * 0.44f;
    float ry = scopeArea.getHeight() * 0.44f;

    for (int i = 0; i < OkrainaAudioProcessor::scopeSize; i += 2)
    {
        float l = audioProcessor.scopeL[i].load (std::memory_order_relaxed);
        float r = audioProcessor.scopeR[i].load (std::memory_order_relaxed);
        float mid = (l + r) * 0.707f;
        float side = (l - r) * 0.707f;

        float px = c.x + juce::jlimit (-1.0f, 1.0f, side) * rx;
        float py = c.y - juce::jlimit (-1.0f, 1.0f, mid) * ry;
        if (i == 0) scopePath.startNewSubPath (px, py);
        else        scopePath.lineTo (px, py);
    }
    g.strokePath (scopePath, juce::PathStrokeType (1.6f));
    g.restoreState();

    g.setColour (juce::Colour (0xEE111511));
    g.fillRect (312, 263, 112, 16);
    g.setColour (waveCol);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    juce::String corrStr = juce::String::fromUTF8 ("КОРРЕЛЯЦИЯ: ") + (smoothCorr >= 0.0f ? "+" : "") + juce::String (smoothCorr, 2);
    g.drawText (corrStr, 310, 263, 116, 16, juce::Justification::centred);

    juce::Rectangle<float> meterRect (925.0f, 140.0f, 26.0f, 412.0f);
    float normLvl = juce::jlimit (0.0f, 1.0f, smoothRms * 2.2f);
    int segments = 46;
    float segH = meterRect.getHeight() / (float) segments;
    for (int s = 0; s < segments; ++s)
    {
        float thresh = (float) s / (float) segments;
        if (normLvl > thresh)
        {
            juce::Colour sc = (thresh > 0.82f) ? juce::Colour (0xFFFF4530)
                            : (thresh > 0.55f ? juce::Colour (0xFFFFB82E)
                                              : juce::Colour (0xFF7BE83A));
            g.setColour (sc.withAlpha (0.85f));
            float sy = meterRect.getBottom() - (s + 1) * segH + 1.0f;
            g.fillRect (meterRect.getX() + 3.0f, sy, meterRect.getWidth() - 6.0f, segH - 2.2f);
        }
    }

    auto drawLed = [&] (int lx, int ly, bool on, juce::Colour col)
    {
        if (on)
        {
            g.setColour (col.withAlpha (0.45f));
            g.fillEllipse ((float) lx - 5.0f, (float) ly - 5.0f, 18.0f, 18.0f);
            g.setColour (col);
            g.fillEllipse ((float) lx, (float) ly, 8.0f, 8.0f);
        }
    };
    drawLed (1019, 148, phaseRBtn.getToggleState(),  juce::Colour (0xFFFF9E3B));
    drawLed (1019, 224, monoBtn.getToggleState(),    juce::Colour (0xFF47D7FF));
    drawLed (1019, 298, deltaBtn.getToggleState(),   juce::Colour (0xFFFF9E3B));
    drawLed (1019, 323, clipperBtn.getToggleState(), juce::Colour (0xFFFF5533));

    int activeStep = audioProcessor.activeStepAtomic.load (std::memory_order_relaxed);
    for (int i = 0; i < 6; ++i)
    {
        int sx = 57 + i * 128;
        int sy = 463;
        int sw = 114;
        int sh = 128;

        juce::String idxStr = juce::String (i + 1);
        int ch = (int) std::round (audioProcessor.apvts.getRawParameterValue ("stepChan" + idxStr)->load());
        bool isCur = (i == activeStep);

        juce::Colour stepCol = (ch == 0) ? juce::Colour (0xFF47D7FF)
                             : (ch == 1 ? juce::Colour (0xFFFF9E3B)
                                        : juce::Colour (0xFF777777));

        if (isCur)
        {
            g.setColour (stepCol.withAlpha (0.85f));
            g.drawRoundedRectangle ((float) sx, (float) sy, (float) sw, (float) sh, 4.0f, 2.5f);
            g.setColour (stepCol.withAlpha (0.16f));
            g.fillRoundedRectangle ((float) sx, (float) sy, (float) sw, (float) sh, 4.0f);
        }

        g.setColour (juce::Colour (0xDD1A1C1E));
        g.fillRoundedRectangle ((float) (sx + 12), (float) (sy + 52), 40.0f, 22.0f, 3.0f);
        g.setColour (stepCol);
        g.setFont (juce::Font (12.0f, juce::Font::bold));
        juce::String chTxt = (ch == 0) ? "L" : (ch == 1 ? "R" : juce::String::fromUTF8 ("ВЫКЛ"));
        g.drawText (chTxt, sx + 12, sy + 52, 40, 22, juce::Justification::centred);
    }

    g.setColour (juce::Colour (0xEE0F1112));
    g.fillRect (40, 608, 460, 18);
    g.setColour (juce::Colour (0xFFB8B2A6));
    g.setFont (juce::Font (11.5f, juce::Font::bold));
    float dL = audioProcessor.currentDelayLAtomic.load();
    float dR = audioProcessor.currentDelayRAtomic.load();
    juce::String tele = juce::String::fromUTF8 ("ТЕЛЕМЕТРИЯ // L: ") + juce::String (dL, 2)
                      + juce::String::fromUTF8 (" мс | R: ") + juce::String (dR, 2)
                      + juce::String::fromUTF8 (" мс // ПОТЁМКИН ОКРАИН // v7.0");
    if (audioProcessor.phaseGuardTriggeredAtomic.load())
        tele += juce::String::fromUTF8 (" [ФАЗА-СТРАЖ]");
    g.drawText (tele, 44, 608, 455, 18, juce::Justification::centredLeft);
}

void OkrainaAudioProcessorEditor::resized()
{
    prevPresetBtn.setBounds (440, 50, 22, 24);
    presetNameLabel.setBounds (466, 50, 206, 24);
    nextPresetBtn.setBounds (676, 50, 22, 24);

    randomBtn.setBounds     (716, 48, 60, 26);
    mutateBtn.setBounds     (782, 48, 66, 26);
    swapBtn.setBounds       (854, 48, 44, 26);
    shiftLeftBtn.setBounds  (950, 48, 28, 26);
    shiftRightBtn.setBounds (982, 48, 28, 26);
    resetBtn.setBounds      (1018, 48, 56, 26);

    macroKnob.setBounds      (548, 174, 210, 210);
    headShadowKnob.setBounds (482, 150, 62, 62);
    concreteKnob.setBounds   (468, 252, 62, 62);
    resonanceKnob.setBounds  (482, 352, 62, 62);
    attackKnob.setBounds     (758, 150, 62, 62);
    tapeKnob.setBounds       (772, 252, 62, 62);
    driftKnob.setBounds      (758, 352, 62, 62);

    phaseRBtn.setBounds  (1006, 134, 34, 34);
    monoBtn.setBounds    (1006, 210, 34, 34);
    deltaBtn.setBounds   (1006, 286, 34, 22);
    clipperBtn.setBounds (1006, 314, 34, 22);
    satKnob.setBounds    (988, 412, 68, 68);

    for (int i = 0; i < 6; ++i)
    {
        int sx = 57 + i * 128;
        int sy = 463;
        stepNumBtns[i].setBounds  (sx + 10, sy + 12, 42, 34);
        stepChanBtns[i].setBounds (sx + 10, sy + 50, 44, 26);
        stepSliders[i].setBounds  (sx + 8,  sy + 94, 52, 24);
        stepMsLabels[i].setBounds (sx + 62, sy + 96, 46, 20);
    }
}
