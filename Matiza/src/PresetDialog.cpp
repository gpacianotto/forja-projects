#include "PresetDialog.h"

#include "Palette.h"

namespace
{
    constexpr int panelWidth  = 380;
    constexpr int panelHeight = 200;
    constexpr int padding     = 20;
    constexpr int rowHeight   = 26;
    constexpr int labelWidth  = 76;

    const juce::String quoteOpen  = juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x9c")); // “
    const juce::String quoteClose = juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x9d")); // ”
}

PresetDialog::PresetDialog (PresetManager& manager) : presets (manager)
{
    for (auto* label : { &nameLabel, &categoryLabel })
    {
        label->setColour (juce::Label::textColourId, Palette::textMuted);
        addAndMakeVisible (*label);
    }

    nameEditor.setColour (juce::TextEditor::backgroundColourId, Palette::widget);
    nameEditor.setColour (juce::TextEditor::textColourId, Palette::text);
    nameEditor.setColour (juce::TextEditor::outlineColourId, Palette::outline);
    nameEditor.setColour (juce::TextEditor::focusedOutlineColourId, Palette::primary);
    nameEditor.onReturnKey = [this] { confirm(); };
    nameEditor.onEscapeKey = [this] { hide(); };
    addAndMakeVisible (nameEditor);

    categoryBox.setEditableText (true);
    addAndMakeVisible (categoryBox);

    confirmButton.setColour (juce::TextButton::buttonColourId, Palette::primary);
    confirmButton.setColour (juce::TextButton::textColourOffId, Palette::background);
    cancelButton.setColour (juce::TextButton::buttonColourId, Palette::widget);
    cancelButton.setColour (juce::TextButton::textColourOffId, Palette::text);
    confirmButton.onClick = [this] { confirm(); };
    cancelButton.onClick  = [this] { hide(); };
    addAndMakeVisible (confirmButton);
    addAndMakeVisible (cancelButton);

    setWantsKeyboardFocus (true);
    setVisible (false);
}

void PresetDialog::showSaveAs()
{
    presets.refresh();

    // Começa com o nome e a categoria do preset atual (Save As de uma variação).
    const auto currentName = presets.getCurrentName();
    nameEditor.setText (currentName == "Init" ? juce::String() : currentName, false);

    categoryBox.clear (juce::dontSendNotification);
    auto categories = presets.getUserCategories();
    categories.addIfNotAlreadyThere (juce::String (PresetLogic::defaultCategory.data()));
    categories.sort (true);
    categoryBox.addItemList (categories, 1);

    const auto currentCategory = presets.canSaveInPlace() ? presets.getCurrentCategory()
                                                          : juce::String (PresetLogic::defaultCategory.data());
    categoryBox.setText (currentCategory, juce::dontSendNotification);

    error.clear();
    setMode (Mode::saveAs);
    setVisible (true);
    toFront (true);
    nameEditor.grabKeyboardFocus();
    nameEditor.selectAll();
}

void PresetDialog::showDelete()
{
    if (! presets.canDelete())
        return;

    message = "Delete " + quoteOpen + presets.getCurrentName() + quoteClose
              + "? The file goes to the Recycle Bin.";
    setMode (Mode::confirmDelete);
    setVisible (true);
    toFront (true);
    grabKeyboardFocus();
}

void PresetDialog::setMode (Mode newMode)
{
    mode = newMode;
    const bool editing = mode == Mode::saveAs;

    for (juce::Component* c : { static_cast<juce::Component*> (&nameLabel), static_cast<juce::Component*> (&categoryLabel),
                                static_cast<juce::Component*> (&nameEditor), static_cast<juce::Component*> (&categoryBox) })
        c->setVisible (editing);

    confirmButton.setButtonText (mode == Mode::saveAs ? "Save" : mode == Mode::confirmOverwrite ? "Replace" : "Delete");
    resized();
    repaint();
}

void PresetDialog::confirm()
{
    switch (mode)
    {
        case Mode::saveAs:
        {
            pendingName     = nameEditor.getText();
            pendingCategory = categoryBox.getText();

            switch (presets.saveAs (pendingName, pendingCategory, false))
            {
                case PresetManager::SaveResult::saved:
                    finish();
                    break;
                case PresetManager::SaveResult::invalidName:
                    error = "Type a name for the preset.";
                    repaint();
                    break;
                case PresetManager::SaveResult::alreadyExists:
                    message = "A preset named " + quoteOpen + pendingName.trim() + quoteClose
                              + " already exists in this category. Replace it?";
                    setMode (Mode::confirmOverwrite);
                    grabKeyboardFocus();
                    break;
                case PresetManager::SaveResult::failed:
                    error = "Could not write the file (check the folder permissions).";
                    repaint();
                    break;
            }
            break;
        }

        case Mode::confirmOverwrite:
            if (presets.saveAs (pendingName, pendingCategory, true) == PresetManager::SaveResult::saved)
                finish();
            else
            {
                error = "Could not write the file (check the folder permissions).";
                setMode (Mode::saveAs);
            }
            break;

        case Mode::confirmDelete:
            presets.deleteCurrent();
            finish();
            break;
    }
}

void PresetDialog::finish()
{
    hide();
    if (onDone)
        onDone();
}

juce::Rectangle<int> PresetDialog::panelBounds() const
{
    return getLocalBounds().withSizeKeepingCentre (juce::jmin (panelWidth, getWidth() - 32),
                                                   juce::jmin (panelHeight, getHeight() - 32));
}

void PresetDialog::resized()
{
    auto panel = panelBounds().reduced (padding);
    panel.removeFromTop (28); // título

    auto buttons = panel.removeFromBottom (rowHeight);
    cancelButton.setBounds (buttons.removeFromRight (84));
    buttons.removeFromRight (8);
    confirmButton.setBounds (buttons.removeFromRight (84));

    panel.removeFromTop (4);
    auto nameRow = panel.removeFromTop (rowHeight);
    nameLabel.setBounds (nameRow.removeFromLeft (labelWidth));
    nameEditor.setBounds (nameRow);

    panel.removeFromTop (8);
    auto categoryRow = panel.removeFromTop (rowHeight);
    categoryLabel.setBounds (categoryRow.removeFromLeft (labelWidth));
    categoryBox.setBounds (categoryRow);
}

void PresetDialog::paint (juce::Graphics& g)
{
    g.fillAll (Palette::background.withAlpha (0.75f));

    const auto panelArea = panelBounds().toFloat();
    g.setColour (Palette::panel);
    g.fillRoundedRectangle (panelArea, 8.0f);
    g.setColour (Palette::outline);
    g.drawRoundedRectangle (panelArea.reduced (0.5f), 8.0f, 1.0f);

    auto area = panelArea.reduced (static_cast<float> (padding));
    const juce::String title = mode == Mode::saveAs ? "Save preset"
                             : mode == Mode::confirmOverwrite ? "Replace preset?" : "Delete preset?";
    g.setColour (Palette::text);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText (title, area.removeFromTop (24.0f), juce::Justification::centredLeft);

    if (mode == Mode::saveAs)
    {
        // Erro logo acima dos botões.
        if (error.isNotEmpty())
        {
            g.setColour (Palette::secondary.brighter (0.3f));
            g.setFont (juce::FontOptions (12.0f));
            g.drawText (error, area.withTrimmedBottom (static_cast<float> (rowHeight) + 4.0f).removeFromBottom (16.0f),
                        juce::Justification::centredLeft);
        }
    }
    else
    {
        g.setColour (Palette::text);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText (message, area.withTrimmedBottom (static_cast<float> (rowHeight) + 8.0f).toNearestInt(),
                          juce::Justification::topLeft, 4);
    }
}

void PresetDialog::mouseDown (const juce::MouseEvent& event)
{
    if (! panelBounds().contains (event.getPosition()))
        hide();
}

bool PresetDialog::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        hide();
        return true;
    }
    if (key == juce::KeyPress::returnKey && mode != Mode::saveAs)
    {
        confirm();
        return true;
    }
    return false;
}
