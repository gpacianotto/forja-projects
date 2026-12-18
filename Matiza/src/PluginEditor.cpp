#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <limits>

#include <BinaryData.h> // logos embutidas (juce_add_binary_data, ver CMakeLists.txt)

#include "EnvelopeTabs.h"
#include "FilterPanel.h"
#include "Graphs.h"
#include "MasterScale.h"
#include "MtsControl.h"
#include "TuningStepsView.h"

namespace
{
    constexpr int headerHeight = 36;
    constexpr int margin       = 12;
    constexpr int gap          = 10;
    constexpr int tabBarDepth  = 30;
    constexpr int titleWidth   = 140; // espaço da logo MTZ no cabeçalho
    constexpr int logoHeight   = 30;  // tamanho mínimo do MTZ (ver _brand/README.md)
    constexpr float logoAspect = 2000.0f / 520.0f; // viewBox do mtz-palha.svg
    constexpr int versionWidth = 60;

    // Tamanho inicial e limites da janela redimensionável. O mínimo é o próprio tamanho
    // inicial: menor que isso, os knobs e os gráficos ficam apertados.
    // RF26: +90 px para a faixa dos macros (antes 840 × 560), as abas mantêm a altura.
    constexpr int defaultWidth  = 840, defaultHeight = 650;
    constexpr int minWidth      = defaultWidth, minHeight = defaultHeight;
    constexpr int maxWidth      = 1680, maxHeight    = 1300;

    // Uma linha de grupos; cada grupo ganha largura proporcional ao seu número de controles,
    // para que todos os knobs da linha tenham o mesmo tamanho.
    void layoutRow (juce::Rectangle<int> area, const std::vector<ParameterGroup*>& groups)
    {
        juce::FlexBox row;
        row.flexDirection = juce::FlexBox::Direction::row;

        for (auto* group : groups)
            row.items.add (juce::FlexItem (*group)
                               .withFlex (static_cast<float> (group->getLayoutWeight()))
                               .withMargin (juce::FlexItem::Margin (0.0f, gap / 2.0f, 0.0f, gap / 2.0f)));

        row.performLayout (area.expanded (gap / 2, 0));
    }

    // Muda um parâmetro de escolha para o índice dado, avisando o host (gesto completo).
    void setChoiceIndex (juce::AudioProcessorValueTreeState& apvts, const char* paramID, int index)
    {
        auto* param = apvts.getParameter (paramID);
        if (param == nullptr || juce::roundToInt (param->convertFrom0to1 (param->getValue())) == index)
            return;

        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (static_cast<float> (index)));
        param->endChangeGesture();
    }

    int choiceIndex (juce::AudioProcessorValueTreeState& apvts, const char* paramID)
    {
        return juce::roundToInt (apvts.getRawParameterValue (paramID)->load());
    }

    // Pontos das formas prontas, usados como ponto de partida no editor (RF15).
    ShapePoints lfoPresetPoints (LfoShape shape)
    {
        using P = ShapePoints::Preset;
        switch (shape)
        {
            case LfoShape::sine:     return ShapePoints::preset (P::sine);
            case LfoShape::triangle: return ShapePoints::preset (P::triangleUp);
            case LfoShape::sawUp:    return ShapePoints::preset (P::sawUp);
            case LfoShape::sawDown:  return ShapePoints::preset (P::sawDown);
            case LfoShape::square:   return ShapePoints::preset (P::square);
            default:                 return ShapePoints::preset (P::flat);
        }
    }

    ShapePoints oscPresetPoints (Waveform wave)
    {
        using P = ShapePoints::Preset;
        switch (wave)
        {
            case Waveform::sine:     return ShapePoints::preset (P::sine);
            case Waveform::saw:      return ShapePoints::preset (P::sawUp);
            case Waveform::square:   return ShapePoints::preset (P::square);
            case Waveform::triangle: return ShapePoints::preset (P::triangleDown);
            default:                 return ShapePoints::preset (P::sawUp);
        }
    }
}

// ----------------------------------------------------------------------------- TabPage

void TabPage::addRow (std::initializer_list<ParameterGroup*> groups, int weight, int rowMaxHeight)
{
    rows.push_back ({ .groups = groups, .weight = weight, .maxHeight = rowMaxHeight });

    for (auto* group : groups)
        addAndMakeVisible (*group);
}

void TabPage::addComponentRow (juce::Component& component, int weight)
{
    rows.push_back ({ .component = &component, .weight = weight });
    addAndMakeVisible (component);
}

void TabPage::setNote (const juce::String& text)
{
    note.setText (text, juce::dontSendNotification);
    note.setJustificationType (juce::Justification::topLeft);
    note.setFont (juce::FontOptions (13.0f));
    note.setColour (juce::Label::textColourId,
                    getLookAndFeel().findColour (juce::Label::textColourId).withAlpha (0.6f));
    addAndMakeVisible (note);
}

void TabPage::resized()
{
    auto area = getLocalBounds().reduced (margin);

    if (noteHeight > 0)
        note.setBounds (area.removeFromBottom (noteHeight));

    if (rows.empty())
        return;

    const int numRows = static_cast<int> (rows.size());
    int totalWeight = 0;
    for (const auto& row : rows)
        totalWeight += row.weight;

    // Altura de uma linha de peso 1.
    const int unitHeight = (area.getHeight() - gap * (numRows - 1)) / totalWeight;

    // Linhas com altura máxima própria liberam espaço para as linhas sem limite próprio.
    int freedHeight = 0, uncappedWeight = 0;
    for (const auto& row : rows)
    {
        if (row.maxHeight > 0)
            freedHeight += juce::jmax (0, unitHeight * row.weight - row.maxHeight);
        else
            uncappedWeight += row.weight;
    }

    for (const auto& row : rows)
    {
        int height = unitHeight * row.weight;
        if (row.maxHeight > 0)
            height = juce::jmin (height, row.maxHeight);
        else if (uncappedWeight > 0)
            height += freedHeight * row.weight / uncappedWeight;

        const auto rowArea = area.removeFromTop (juce::jmin (maxRowHeight, height));
        if (row.component != nullptr)
            row.component->setBounds (rowArea);
        else
            layoutRow (rowArea, row.groups);
        area.removeFromTop (gap);
    }

    if (noteHeight == 0)
        note.setBounds (area); // a nota ocupa o espaço que sobrar embaixo
}

// ----------------------------------------------------------------------------- PluginEditor

PluginEditor::PluginEditor (PluginProcessor& processor)
    : AudioProcessorEditor (processor),
      pluginProcessor (processor),
      modulationModel (processor.apvts, &processor.modulationDisplay),
      macroStrip (processor),
      presetBar (processor.getPresetManager()),
      presetDialog (processor.getPresetManager())
{
    setLookAndFeel (&lookAndFeel);

    auto& apvts = processor.apvts;

    // --- Aba Oscillators (RF6) ---
    for (size_t i = 0; i < oscillatorGroups.size(); ++i)
    {
        auto& group = oscillatorGroups[i];
        group.add (std::make_unique<Toggle> (apvts, ParamIDs::oscOn[i],     "On"));
        group.add (std::make_unique<Choice> (apvts, ParamIDs::oscWave[i],   "Waveform"));

        // Sem a fundamental (RF22), ao lado da forma de onda. Com Sine fica apagado.
        auto& noFund = group.add (std::make_unique<Toggle> (apvts, ParamIDs::oscNoFund[i], "No Fund"));
        noFund.getButton().setTooltip ("Remove the fundamental (1st harmonic): keeps a wide unison bass "
                                       "out of the low end. Not available with Sine.");
        noFundControls[i] = &noFund;

        if (auto* waveParam = apvts.getParameter (ParamIDs::oscWave[i]))
        {
            noFundWaveAttachments[i] = std::make_unique<juce::ParameterAttachment> (*waveParam, [this, i] (float value)
            {
                const bool usable = static_cast<Waveform> (juce::roundToInt (value)) != Waveform::sine;
                noFundControls[i]->setEnabled (usable);
                noFundControls[i]->setAlpha (usable ? 1.0f : 0.4f);
            });
            noFundWaveAttachments[i]->sendInitialUpdate();
        }

        group.add (std::make_unique<OscillatorGraph> (
            apvts, i,
            [this, i] { return pluginProcessor.getOscPoints (i); },
            [this, i] (juce::Component& target) { openOscShapeEditor (i, target); }));
        group.add (std::make_unique<Knob>   (apvts, ParamIDs::oscLevel[i],  "Level"))
            .enableModulation (modulationModel, ModMatrix::oscLevelDest (i));
        group.add (std::make_unique<Knob>   (apvts, ParamIDs::oscOctave[i], "Octave"));
        // Pitch do oscilador no knob de Steps: 100 % = 24 passos, metade da faixa de 48.
        group.add (std::make_unique<Knob>   (apvts, ParamIDs::oscSteps[i],  "Steps"))
            .enableModulation (modulationModel, ModMatrix::oscPitchDest (i), 0.5f);
        group.add (std::make_unique<Knob>   (apvts, ParamIDs::oscFine[i],   "Fine"))
            .enableModulation (modulationModel, ModMatrix::oscFineDest (i));

        // Unison (RF12) numa linha própria, com o gráfico das cópias à esquerda (RF19).
        auto& unison = unisonGroups[i];
        unison.setDisplay (std::make_unique<UnisonGraph> (apvts, i, [this] { return currentScaleLines(); }),
                           0.5f, ParameterGroup::DisplayPlacement::left);
        unison.add (std::make_unique<Knob> (apvts, ParamIDs::oscUnison[i], "Unison"));
        unison.add (std::make_unique<Knob> (apvts, ParamIDs::oscDetune[i], "Detune"))
            .enableModulation (modulationModel, ModMatrix::oscDetuneDest (i)); // RF27
        unison.add (std::make_unique<Knob> (apvts, ParamIDs::oscBlend[i],  "Blend"))
            .enableModulation (modulationModel, ModMatrix::oscBlendDest (i));
        unison.add (std::make_unique<Knob> (apvts, ParamIDs::oscWidth[i],  "Width"))
            .enableModulation (modulationModel, ModMatrix::oscWidthDest (i));

        // Uma sub-aba por oscilador: o oscilador em cima, o unison embaixo (que cresce com a janela).
        oscillatorPages[i].addRow ({ &group }, 1, 170);
        oscillatorPages[i].addRow ({ &unison }, 1);
    }

    // Sub e ruído (RF28), na 4ª sub-aba.
    subGroup.add (std::make_unique<Toggle> (apvts, ParamIDs::subOn,     "On"));
    subGroup.add (std::make_unique<Choice> (apvts, ParamIDs::subWave,   "Waveform"));
    subGroup.add (std::make_unique<Knob>   (apvts, ParamIDs::subOctave, "Octave"));
    subGroup.add (std::make_unique<Knob>   (apvts, ParamIDs::subLevel,  "Level"))
        .enableModulation (modulationModel, ModMatrix::Dest::subLevel);

    noiseGroup.add (std::make_unique<Toggle> (apvts, ParamIDs::noiseOn,     "On"));
    noiseGroup.add (std::make_unique<Toggle> (apvts, ParamIDs::noiseStereo, "Stereo"));
    noiseGroup.add (std::make_unique<Knob>   (apvts, ParamIDs::noiseLevel,  "Level"))
        .enableModulation (modulationModel, ModMatrix::Dest::noiseLevel);
    noiseGroup.add (std::make_unique<Knob>   (apvts, ParamIDs::noiseColor,  "Color"))
        .enableModulation (modulationModel, ModMatrix::Dest::noiseColor);

    subNoisePage.addRow ({ &subGroup, &noiseGroup }, 1, 170);
    subNoisePage.setNote ("Sub follows the played note (bend, glide and tuning included), one to three "
                          "octaves down, always mono and centred.\n"
                          "Noise Color: 0 % = pink (darker), 100 % = white (brighter). "
                          "Use the S and N buttons in the Filter group to send them through the filter.");

    oscillatorTabs.setTabBarDepth (26);
    oscillatorTabs.setOutline (0);
    oscillatorTabs.setIndent (0);
    for (size_t i = 0; i < oscillatorPages.size(); ++i)
        oscillatorTabs.addTab ("Osc " + juce::String (i + 1),
                               lookAndFeel.findColour (juce::ResizableWindow::backgroundColourId),
                               &oscillatorPages[i], false);
    oscillatorTabs.addTab ("Sub & Noise", lookAndFeel.findColour (juce::ResizableWindow::backgroundColourId),
                           &subNoisePage, false);

    // --- Aba Amp & Filter ---
    voiceGroup.add (std::make_unique<Choice> (apvts, ParamIDs::voiceMode, "Mode"));
    voiceGroup.add (std::make_unique<Toggle> (apvts, ParamIDs::legato,    "Legato"));
    voiceGroup.add (std::make_unique<Knob>   (apvts, ParamIDs::glide,     "Glide"));

    outputGroup.add (std::make_unique<Knob> (apvts, ParamIDs::gain, "Volume"))
        .enableModulation (modulationModel, ModMatrix::Dest::volume); // RF27

    // Envelope de volume e de modulação em abas internas, cada um com gráfico e 4 knobs.
    envelopeGroup.add (std::make_unique<EnvelopeTabs> (apvts, processor.envelopeDisplay, processor.modEnvDisplay))
        .enableModulation (modulationModel); // RF27
    envelopeGroup.setLayoutWeight (4); // ocupa a largura de 4 knobs, como antes

    filterGroup.add (std::make_unique<Knob> (apvts, ParamIDs::cutoff, "Cutoff"))
        .enableModulation (modulationModel, ModMatrix::Dest::cutoff);
    filterGroup.add (std::make_unique<Knob> (apvts, ParamIDs::reso,   "Resonance"))
        .enableModulation (modulationModel, ModMatrix::Dest::resonance);
    filterGroup.add (std::make_unique<Knob> (apvts, ParamIDs::filterDrive, "Drive")) // RF29
        .enableModulation (modulationModel, ModMatrix::Dest::filterDrive);

    // Acima dos knobs do filtro: tipo, inclinação, botões 1 2 3 (RF24) e o gráfico (RF9).
    // (Os knobs do envelope ficam dentro das abas.)
    filterGroup.setDisplay (std::make_unique<FilterPanel> (apvts, processor.modulationDisplay));

    ampFilterPage.addRow ({ &voiceGroup, &outputGroup });
    ampFilterPage.addRow ({ &envelopeGroup, &filterGroup }, 2); // linha com gráficos: o dobro da altura

    // --- Aba Matrix (RF10) --- só os 32 slots (RF27) (o Mod Env fica nas abas do Envelope).
    slotsGroup.add (std::make_unique<ModSlotList> (apvts, modulationModel));
    matrixPage.addRow ({ &slotsGroup });
    matrixPage.setMaxRowHeight (360); // linhas dos slots sem esticar demais em janelas altas

    // --- Aba LFOs (RF11) ---
    for (size_t k = 0; k < lfoGroups.size(); ++k)
    {
        auto& group = lfoGroups[k];
        auto& controls = lfoSyncControls[k];

        group.add (std::make_unique<Choice> (apvts, ParamIDs::lfoShape[k], "Shape"));
        auto& rateKnob = group.add (std::make_unique<Knob> (apvts, ParamIDs::lfoRate[k], "Rate"));
        rateKnob.enableModulation (modulationModel, ModMatrix::lfoRateDest (k)); // RF27 (só no Retrigger)
        controls.rate = &rateKnob;
        group.add (std::make_unique<Toggle> (apvts, ParamIDs::lfoSync[k], "Sync"));
        controls.division = &group.add (std::make_unique<Choice> (apvts, ParamIDs::lfoDivision[k], "Division"));
        group.add (std::make_unique<Choice> (apvts, ParamIDs::lfoTrigger[k], "Trigger"));

        // Editor da forma (RF15) à esquerda: o grupo é largo e baixo, então os controles
        // ficam com a altura toda e o knob Rate não encolhe.
        group.setDisplay (makeLfoShapeEditor (k), 0.55f, ParameterGroup::DisplayPlacement::left);

        if (auto* syncParam = apvts.getParameter (ParamIDs::lfoSync[k]))
        {
            controls.syncAttachment = std::make_unique<juce::ParameterAttachment> (
                *syncParam, [this, k] (float value) { setLfoSynced (k, value > 0.5f); });
            controls.syncAttachment->sendInitialUpdate();
        }

        lfoPage.addRow ({ &group });
    }

    // --- Fontes arrastáveis (cabeçalho) ---
    for (auto source : { ModMatrix::Source::velocity, ModMatrix::Source::modWheel, ModMatrix::Source::aftertouch,
                         ModMatrix::Source::keyTrack, ModMatrix::Source::modEnv,
                         ModMatrix::Source::lfo1, ModMatrix::Source::lfo2, ModMatrix::Source::lfo3 })
    {
        sourceChips.push_back (std::make_unique<SourceChip> (source));
        addAndMakeVisible (*sourceChips.back());
    }

    // --- Aba Tuning (RF8) ---
    tuningGroup.add (std::make_unique<Toggle> (apvts, ParamIDs::tuningLock, "Lock"));
    auto& mtsControl = tuningGroup.add (std::make_unique<MtsControl> (processor)); // RF18
    internalTuningControls.push_back (&tuningGroup.add (std::make_unique<Knob> (apvts, ParamIDs::edo,     "EDO")));
    internalTuningControls.push_back (&tuningGroup.add (std::make_unique<Knob> (apvts, ParamIDs::baseHz,  "Base Freq")));
    internalTuningControls.push_back (&tuningGroup.add (std::make_unique<Knob> (apvts, ParamIDs::refNote, "Ref Note")));
    bendRangeControl = &tuningGroup.add (std::make_unique<Knob> (apvts, ParamIDs::bendSteps, "Bend Range"));
    // Gráfico dos steps da EDO (RF16): ocupa o grupo inteiro (sem controles próprios).
    stepsGroup.setDisplay (std::make_unique<TuningStepsView> (processor), 1.0f, ParameterGroup::DisplayPlacement::left);

    stepsGroup.setLayoutWeight (1); // sem controles, o peso seria 0 e o grupo ficaria sem largura

    // Harmônicos alinhados (RF21): gráfico à esquerda e o knob Align. É timbre, não afinação,
    // então o Lock não trava o knob.
    harmonicsGroup.setDisplay (std::make_unique<HarmonicsGraph> ([this] { return harmonicsSnapshot(); }),
                               0.85f, ParameterGroup::DisplayPlacement::left);
    harmonicsGroup.add (std::make_unique<Knob> (apvts, ParamIDs::harmonicAlign, "Align"))
        .enableModulation (modulationModel, ModMatrix::Dest::align); // RF27

    // Steps e Harmonic Align em sub-abas, cada um com a largura toda (decidido em 16/11/2026:
    // lado a lado, o gráfico dos steps ficava espremido). Os knobs da afinação ficam em cima,
    // visíveis nas duas: mudar a EDO e ver os harmônicos seguirem.
    stepsSubPage.addRow ({ &stepsGroup });
    harmonicsSubPage.addRow ({ &harmonicsGroup });

    tuningSubTabs.setTabBarDepth (26);
    tuningSubTabs.setOutline (0);
    tuningSubTabs.setIndent (0);
    const auto subTabColour = lookAndFeel.findColour (juce::ResizableWindow::backgroundColourId);
    tuningSubTabs.addTab ("Steps",          subTabColour, &stepsSubPage,     false);
    tuningSubTabs.addTab ("Harmonic Align", subTabColour, &harmonicsSubPage, false);

    tuningPage.addRow ({ &tuningGroup }, 1, 170);
    tuningPage.addComponentRow (tuningSubTabs, 2);
    tuningPage.setNoteHeight (36);
    tuningPage.setNote ("Lock protects the tuning knobs from accidental changes in this window. "
                        "Host automation still applies.\n"
                        "Tuning changes affect the next notes played; held notes keep their pitch. "
                        "While following an MTS-ESP master, its tuning applies, held notes included.");

    // --- Abas ---
    const auto tabColour = lookAndFeel.findColour (juce::ResizableWindow::backgroundColourId);
    tabs.setTabBarDepth (tabBarDepth);
    tabs.setOutline (0);
    // false = as abas não apagam as páginas (elas são membros do editor).
    tabs.addTab ("Oscillators",  tabColour, &oscillatorTabs,  false);
    tabs.addTab ("Amp & Filter", tabColour, &ampFilterPage,   false);
    tabs.addTab ("Matrix",       tabColour, &matrixPage,      false);
    tabs.addTab ("LFOs",         tabColour, &lfoPage,         false);
    tabs.addTab ("Tuning",       tabColour, &tuningPage,      false);
    addAndMakeVisible (tabs);
    addAndMakeVisible (macroStrip); // RF26

    // Trava: o callback recebe o valor do parâmetro (0 ou 1) quando ele muda, inclusive ao
    // carregar um set. sendInitialUpdate aplica o valor atual já na abertura da janela.
    if (auto* lockParam = apvts.getParameter (ParamIDs::tuningLock))
    {
        tuningLockAttachment = std::make_unique<juce::ParameterAttachment> (
            *lockParam, [this] (float value) { setTuningLocked (value > 0.5f); });
        tuningLockAttachment->sendInitialUpdate();
    }

    // Master do MTS-ESP (RF18): seguindo o master, os knobs da afinação interna não valem.
    mtsControl.setOnFollowingChanged ([this] (bool following)
    {
        followingMaster = following;
        updateTuningControls();
    });

    // Logo MTZ (assets/mtz-palha.svg, embutido pelo CMake). Carregada uma vez aqui, nunca no
    // paint. A cor do arquivo é trocada pela da paleta, para seguir a Palette se ela mudar.
    if (auto logo = juce::Drawable::createFromImageData (BinaryData::mtzpalha_svg, BinaryData::mtzpalha_svgSize))
    {
        logo->replaceColour (juce::Colour (0xffd9a441), Palette::primary);
        auto logoHover = logo->createCopy();
        logoHover->replaceColour (Palette::primary, Palette::primary.brighter (0.35f));
        logoButton.setImages (logo.get(), logoHover.get()); // o botão guarda cópias
    }
    logoButton.setEdgeIndent (0);
    logoButton.setColour (juce::DrawableButton::backgroundColourId, juce::Colours::transparentBlack);
    logoButton.setColour (juce::DrawableButton::backgroundOnColourId, juce::Colours::transparentBlack);
    logoButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    logoButton.setTooltip ("About Matiza");
    logoButton.onClick = [this] { aboutOverlay.show(); };
    addAndMakeVisible (logoButton);

    // Presets (RF25). A barra vai depois das abas para ficar por cima da fileira delas.
    presetBar.onSaveAs = [this] { presetDialog.showSaveAs(); };
    presetBar.onDelete = [this] { presetDialog.showDelete(); };
    presetDialog.onDone = [this] { presetBar.refreshText(); };
    addAndMakeVisible (presetBar);
    addChildComponent (presetDialog); // invisível até Save As ou Delete

    addChildComponent (aboutOverlay); // invisível até clicar na logo

    // MIDI Learn (RF23): ver cliques em qualquer componente (para cancelar com clique fora) e
    // piscar o knob que espera um CC.
    addMouseListener (this, true);
    setWantsKeyboardFocus (true);
    startTimerHz (10);

    setResizable (true, true); // true, true = pode redimensionar e mostra a alça no canto
    setResizeLimits (minWidth, minHeight, maxWidth, maxHeight);
    setSize (defaultWidth, defaultHeight);
}

PluginEditor::~PluginEditor()
{
    stopTimer();

    // Desligar o LookAndFeel antes que ele (um membro) seja destruído.
    setLookAndFeel (nullptr);
}

// ----------------------------------------------------------------------------- MIDI Learn (RF23)

int PluginEditor::midiCcFor (const juce::String& paramID) const
{
    return pluginProcessor.midiLearn.ccFor (paramID);
}

bool PluginEditor::isMidiLearning (const juce::String& paramID) const
{
    return pluginProcessor.midiLearn.getLearningParameter() == paramID;
}

void PluginEditor::startMidiLearn (const juce::String& paramID, juce::Component& knob)
{
    if (midiLearnKnob != nullptr)
        midiLearnKnob->repaint(); // apaga o contorno do knob que esperava antes

    pluginProcessor.midiLearn.startLearning (paramID);
    midiLearnKnob = &knob;
    knob.repaint();
}

void PluginEditor::cancelMidiLearn()
{
    pluginProcessor.midiLearn.cancelLearning();
    if (midiLearnKnob != nullptr)
        midiLearnKnob->repaint();
    midiLearnKnob = nullptr;
}

void PluginEditor::removeMidiMapping (const juce::String& paramID)
{
    pluginProcessor.midiLearn.remove (paramID);
    repaint();
}

void PluginEditor::mouseDown (const juce::MouseEvent& e)
{
    // Chega aqui de qualquer componente da janela (addMouseListener no construtor).
    if (pluginProcessor.midiLearn.getLearningParameter().isEmpty())
        return;

    auto* clicked = e.eventComponent;
    const bool onLearningKnob = midiLearnKnob != nullptr
                             && (clicked == midiLearnKnob.getComponent() || midiLearnKnob->isParentOf (clicked));
    if (! onLearningKnob)
        cancelMidiLearn();
}

bool PluginEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && pluginProcessor.midiLearn.getLearningParameter().isNotEmpty())
    {
        cancelMidiLearn();
        return true;
    }
    return false;
}

void PluginEditor::timerCallback()
{
    const bool learning = pluginProcessor.midiLearn.getLearningParameter().isNotEmpty();

    if (learning && midiLearnKnob != nullptr)
        midiLearnKnob->repaint(); // pisca

    // CC aprendido, mapeamento removido ou mudado noutra instância: redesenha os "CC n".
    const auto revision = pluginProcessor.midiLearn.getRevision();
    if (revision != drawnMidiRevision)
    {
        drawnMidiRevision = revision;
        if (! learning)
            midiLearnKnob = nullptr;
        repaint();
    }
}

ScaleLines::Lines PluginEditor::currentScaleLines()
{
    // Os steps vizinhos do step 0 dentro de ±100 ¢ (o eixo do gráfico do unison, RF19).
    constexpr double rangeCents = 100.0;

    // Seguindo um master do MTS-ESP (RF18): as notas da tabela dele em volta do step 0.
    const auto master = pluginProcessor.getMasterDisplay();
    if (master.active)
    {
        const int refNote = juce::roundToInt (pluginProcessor.apvts.getRawParameterValue (ParamIDs::refNote)->load());
        const auto layout = MasterScale::build (master.hz, master.refKey, master.periodRatio, refNote);

        return ScaleLines::around ([&] (int k)
        {
            const int note = layout.refNote + k;
            if (note < 0 || note >= MasterScale::numMidiNotes)
                return std::numeric_limits<double>::quiet_NaN(); // fim do teclado: para de procurar
            return 1200.0 * std::log2 (MasterScale::safeHz (master.hz, note) / layout.refHz);
        }, rangeCents);
    }

    // Afinação interna: EDO, com a afinação desenhada (RF17) se houver.
    const int edo = juce::jmax (1, juce::roundToInt (pluginProcessor.apvts.getRawParameterValue (ParamIDs::edo)->load()));
    const auto& table = pluginProcessor.getTuningTable();
    return ScaleLines::around ([&] (int k) { return table.stepsToCents (k, edo); }, rangeCents);
}

HarmonicsView::Snapshot PluginEditor::harmonicsSnapshot()
{
    auto& apvts = pluginProcessor.apvts;
    auto paramValue = [&apvts] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    HarmonicsView::Snapshot snapshot;

    // Forma do primeiro oscilador ligado (o Align vale para os três; o gráfico mostra um).
    std::size_t osc = 0;
    for (std::size_t i = 0; i < ParamIDs::numOscillators; ++i)
        if (paramValue (ParamIDs::oscOn[i]) > 0.5f) { osc = i; break; }

    const auto waveform = static_cast<Waveform> (juce::roundToInt (paramValue (ParamIDs::oscWave[osc])));
    snapshot.oscIndex = static_cast<int> (osc);
    snapshot.waveform = static_cast<int> (waveform);

    if (waveform == Waveform::custom)
    {
        const auto& points = pluginProcessor.getOscPoints (osc);
        if (! customRecipeReady[osc] || ! (points == recipePoints[osc]))
        {
            std::vector<float> cycle (Wavetables::tableSize);
            for (int i = 0; i < Wavetables::tableSize; ++i)
                cycle[static_cast<std::size_t> (i)] = points.evaluate (static_cast<double> (i) / Wavetables::tableSize);
            customRecipes[osc] = AlignedSpectrum::recipeFromCycle (cycle.data());
            recipePoints[osc] = points;
            customRecipeReady[osc] = true;
        }
        snapshot.recipe = customRecipes[osc];
    }
    else
    {
        snapshot.recipe = AlignedSpectrum::builtinRecipe (waveform);
    }

    // Oscilador sem a fundamental (RF22): a barra do 1º harmônico some (com Sine o botão não vale).
    if (paramValue (ParamIDs::oscNoFund[osc]) > 0.5f && waveform != Waveform::sine)
    {
        snapshot.recipe.sinAmp[0] = 0.0f;
        snapshot.recipe.cosAmp[0] = 0.0f;
    }

    // A mesma afinação da voz: parâmetros + afinação desenhada, ou a tabela do master.
    TuningEngine tuning;
    TuningEngine::Settings settings;
    settings.edo       = juce::jmax (1, juce::roundToInt (paramValue (ParamIDs::edo)));
    settings.baseHz    = paramValue (ParamIDs::baseHz);
    settings.refNote   = juce::roundToInt (paramValue (ParamIDs::refNote));
    settings.bendSteps = paramValue (ParamIDs::bendSteps);
    settings.table     = pluginProcessor.getTuningTable();
    tuning.setSettings (settings);

    const auto master = pluginProcessor.getMasterDisplay();
    snapshot.master = master.active;
    if (master.active)
    {
        TuningEngine::MasterTuning masterTuning;
        masterTuning.active = true;
        masterTuning.hz = master.hz;
        tuning.setMasterTuning (masterTuning);
    }

    // Nota: a mais grave segurada (a base do acorde); sem nota, a referência da afinação.
    int note = -1;
    for (const auto& voice : pluginProcessor.voicePitchDisplay)
        if (voice.held.load() && (note < 0 || voice.midiNote.load() < note))
            note = voice.midiNote.load();

    snapshot.noteHeld = note >= 0;
    if (note < 0)
        note = master.active && master.refKey >= 0 ? master.refKey : settings.refNote;
    snapshot.note = note;

    const int oscSteps = juce::roundToInt (paramValue (ParamIDs::oscSteps[osc]));
    HarmonicsView::compute (snapshot, tuning, note, oscSteps, paramValue (ParamIDs::harmonicAlign) / 100.0);
    return snapshot;
}

void PluginEditor::setTuningLocked (bool locked)
{
    tuningLocked = locked;
    updateTuningControls();
}

void PluginEditor::updateTuningControls()
{
    auto setUsable = [] (juce::Component* control, bool usable)
    {
        control->setEnabled (usable);
        control->setAlpha (usable ? 1.0f : 0.4f); // apagado = travado ou sem efeito
    };

    for (auto* control : internalTuningControls)
        setUsable (control, ! tuningLocked && ! followingMaster);

    setUsable (bendRangeControl, ! tuningLocked);
}

void PluginEditor::setLfoSynced (size_t lfoIndex, bool synced)
{
    auto& controls = lfoSyncControls[lfoIndex];

    // Antes do primeiro sendInitialUpdate os ponteiros já existem (são preenchidos antes).
    controls.rate->setEnabled (! synced);
    controls.rate->setAlpha (synced ? 0.4f : 1.0f);
    controls.division->setEnabled (synced);
    controls.division->setAlpha (synced ? 1.0f : 0.4f);
}

void PluginEditor::paint (juce::Graphics& g)
{
    g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));

    auto header = getLocalBounds().reduced (margin, 0).removeFromTop (headerHeight + margin / 2);

    g.setColour (getLookAndFeel().findColour (juce::Label::textColourId).withAlpha (0.5f));
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("v" JucePlugin_VersionString, header, juce::Justification::centredRight);
}

void PluginEditor::resized()
{
    auto area = getLocalBounds();
    auto header = area.removeFromTop (headerHeight + margin / 2);
    // Faixa dos macros (RF26) embaixo, com as mesmas margens laterais das páginas.
    auto macroArea = area.removeFromBottom (MacroStrip::preferredHeight + margin / 2);
    macroStrip.setBounds (macroArea.reduced (margin, 0).withTrimmedBottom (margin / 2));

    tabs.setBounds (area);
    aboutOverlay.setBounds (getLocalBounds());
    presetDialog.setBounds (getLocalBounds());

    // Barra de presets (RF25) no espaço livre à direita das abas, na mesma fileira.
    {
        auto& tabBar = tabs.getTabbedButtonBar();
        const int lastTab = tabBar.getNumTabs() - 1;
        const int tabsRight = lastTab >= 0 && tabBar.getTabButton (lastTab) != nullptr
                                ? tabs.getX() + tabBar.getX() + tabBar.getTabButton (lastTab)->getRight()
                                : area.getX();
        auto barArea = area.withHeight (tabBarDepth).withTrimmedRight (margin);
        barArea.setLeft (juce::jmax (tabsRight + 16, barArea.getRight() - 380));
        presetBar.setBounds (barArea.reduced (0, 3));
    }

    // Logo MTZ à esquerda, centralizada na altura, com a proporção do arquivo.
    const auto titleArea = header.reduced (margin, 0).removeFromLeft (titleWidth);
    logoButton.setBounds (titleArea.withWidth (juce::roundToInt (logoHeight * logoAspect))
                                   .withSizeKeepingCentre (juce::roundToInt (logoHeight * logoAspect), logoHeight)
                                   .withX (titleArea.getX()));

    // Alças das fontes entre o nome e a versão, divididas igualmente.
    auto chipsArea = header.reduced (margin, 0);
    chipsArea.removeFromLeft (titleWidth);
    chipsArea.removeFromRight (versionWidth);
    chipsArea = chipsArea.withSizeKeepingCentre (chipsArea.getWidth(), 24);

    const int numChips = static_cast<int> (sourceChips.size());
    const int chipWidth = juce::jmin (90, (chipsArea.getWidth() - 4 * (numChips - 1)) / numChips);
    for (auto& chip : sourceChips)
    {
        chip->setBounds (chipsArea.removeFromLeft (chipWidth));
        chipsArea.removeFromLeft (4);
    }
}

// ----------------------------------------------------------------------------- Formas desenhadas (RF15)

std::unique_ptr<ShapeEditor> PluginEditor::makeLfoShapeEditor (std::size_t lfo)
{
    auto editor = std::make_unique<ShapeEditor>();
    auto& apvts = pluginProcessor.apvts;
    const char* shapeID = ParamIDs::lfoShape[lfo];

    // Mostra a forma desenhada (Custom) ou os pontos da forma pronta escolhida.
    editor->getPoints = [this, &apvts, shapeID, lfo]
    {
        const auto shape = static_cast<LfoShape> (choiceIndex (apvts, shapeID));
        return shape == LfoShape::custom ? pluginProcessor.getLfoPoints (lfo) : lfoPresetPoints (shape);
    };

    // A primeira edição de uma forma pronta parte dos pontos dela e liga o Custom.
    editor->onEdit = [this, &apvts, shapeID, lfo] (const ShapePoints& points)
    {
        pluginProcessor.setLfoPoints (lfo, points);
        setChoiceIndex (apvts, shapeID, static_cast<int> (LfoShape::custom));
    };

    editor->isEditable = [&apvts, shapeID]
    {
        return static_cast<LfoShape> (choiceIndex (apvts, shapeID)) != LfoShape::sampleHold;
    };
    editor->notEditableMessage = "Sample & Hold: a new random value every cycle (not drawable)";

    editor->getPlayhead = [this, lfo] { return pluginProcessor.lfoDisplayPhase[lfo].load(); };
    return editor;
}

std::unique_ptr<ShapeEditor> PluginEditor::makeOscShapeEditor (std::size_t osc)
{
    auto editor = std::make_unique<ShapeEditor>();
    auto& apvts = pluginProcessor.apvts;
    const char* waveID = ParamIDs::oscWave[osc];

    editor->getPoints = [this, &apvts, waveID, osc]
    {
        const auto wave = static_cast<Waveform> (choiceIndex (apvts, waveID));
        return wave == Waveform::custom ? pluginProcessor.getOscPoints (osc) : oscPresetPoints (wave);
    };

    editor->onEdit = [this, &apvts, waveID, osc] (const ShapePoints& points)
    {
        pluginProcessor.setOscPoints (osc, points);
        setChoiceIndex (apvts, waveID, static_cast<int> (Waveform::custom));
    };

    return editor;
}

void PluginEditor::openOscShapeEditor (std::size_t osc, juce::Component& target)
{
    auto editor = makeOscShapeEditor (osc);
    editor->setSize (juce::jmin (520, getWidth() - 40), juce::jmin (280, getHeight() - 80));

    // Janela flutuante (balão) dentro da janela do plugin, apontando para o gráfico clicado.
    // Fecha sozinha ao clicar fora. O CallOutBox vira dono do editor.
    juce::CallOutBox::launchAsynchronously (std::move (editor), getLocalArea (&target, target.getLocalBounds()), this);
}
