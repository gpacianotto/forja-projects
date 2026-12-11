#include "PresetBar.h"

#include <map>

#include "Palette.h"

namespace
{
    void styleButton (juce::TextButton& button)
    {
        button.setColour (juce::TextButton::buttonColourId, Palette::widget);
        button.setColour (juce::TextButton::textColourOffId, Palette::text);
        button.setConnectedEdges (0);
    }

    // IDs dos itens do menu de ações (0 é "menu fechado sem escolha").
    enum ActionId { actionSave = 1, actionSaveAs, actionInit, actionDelete, actionKeepTuning, actionOpenFolder, actionRefresh };
}

PresetBar::PresetBar (PresetManager& manager) : presets (manager)
{
    for (auto* button : { &previousButton, &nextButton, &nameButton, &menuButton })
    {
        styleButton (*button);
        addAndMakeVisible (*button);
    }

    previousButton.setTooltip ("Previous preset");
    nextButton.setTooltip ("Next preset");
    nameButton.setTooltip ("Browse presets");
    menuButton.setTooltip ("Save, Save As, Init, Delete, Keep tuning");

    previousButton.onClick = [this] { presets.step (-1); refreshText(); };
    nextButton.onClick     = [this] { presets.step (+1); refreshText(); };
    nameButton.onClick     = [this] { showPresetMenu(); };
    menuButton.onClick     = [this] { showActionsMenu(); };

    refreshText();
    startTimerHz (10); // o "*" aparece quando um knob ou a automação mudam o som
}

void PresetBar::refreshText()
{
    const auto text = presets.getDisplayText();
    if (nameButton.getButtonText() != text)
        nameButton.setButtonText (text);
}

void PresetBar::resized()
{
    auto area = getLocalBounds();
    constexpr int arrowWidth = 26;

    menuButton.setBounds (area.removeFromRight (arrowWidth + 4));
    area.removeFromRight (4);
    nextButton.setBounds (area.removeFromRight (arrowWidth));
    previousButton.setBounds (area.removeFromLeft (arrowWidth));
    area.reduce (2, 0);
    nameButton.setBounds (area);
}

void PresetBar::showPresetMenu()
{
    presets.refresh(); // pega presets salvos ou copiados para a pasta enquanto o plugin estava aberto

    const auto& entries = presets.getEntries();
    const int current = presets.getCurrentIndex();

    // Um submenu por categoria, dentro de Factory e de User. std::map ordena as categorias.
    // O ID de cada item é o índice na lista + 1 (0 = nada escolhido).
    juce::PopupMenu factoryMenu, userMenu;
    std::map<juce::String, juce::PopupMenu> factoryCategories, userCategories;

    for (std::size_t i = 0; i < entries.size(); ++i)
    {
        const auto& entry = entries[i];
        const juce::String name = juce::String::fromUTF8 (entry.name.c_str());
        const juce::String category = juce::String::fromUTF8 (entry.category.c_str());
        const int id = static_cast<int> (i) + 1;
        const bool ticked = static_cast<int> (i) == current;

        if (entry.factory && category.isEmpty())
            factoryMenu.addItem (id, name, true, ticked); // o Init fica direto no Factory
        else if (entry.factory)
            factoryCategories[category].addItem (id, name, true, ticked);
        else
            userCategories[category].addItem (id, name, true, ticked);
    }

    for (auto& [category, submenu] : factoryCategories)
        factoryMenu.addSubMenu (category, submenu);
    for (auto& [category, submenu] : userCategories)
        userMenu.addSubMenu (category, submenu);

    if (userCategories.empty())
        userMenu.addItem (-1, "(no presets saved yet)", false);

    juce::PopupMenu menu;
    menu.addSubMenu ("Factory", factoryMenu);
    menu.addSubMenu ("User", userMenu);

    // Async: o menu não trava a thread da interface (o callback roda quando ele fecha).
    // SafePointer: se a janela fechar com o menu aberto, o callback não usa a barra destruída.
    juce::Component::SafePointer<PresetBar> safeThis (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&nameButton),
                        [safeThis] (int result)
    {
        if (safeThis == nullptr || result <= 0)
            return;

        auto& bar = *safeThis;
        const auto& list = bar.presets.getEntries();
        if (result <= static_cast<int> (list.size()))
            bar.presets.load (list[static_cast<std::size_t> (result - 1)]);
        bar.refreshText();
    });
}

void PresetBar::showActionsMenu()
{
    juce::PopupMenu menu;
    menu.addItem (actionSave, presets.canSaveInPlace() ? "Save" : "Save...");
    menu.addItem (actionSaveAs, "Save As...");
    menu.addItem (actionInit, "Init");
    menu.addItem (actionDelete, "Delete...", presets.canDelete());
    menu.addSeparator();
    menu.addItem (actionKeepTuning, "Keep tuning when loading", true, presets.getKeepTuning());
    menu.addSeparator();
    menu.addItem (actionOpenFolder, "Open presets folder");
    menu.addItem (actionRefresh, "Refresh list");

    juce::Component::SafePointer<PresetBar> safeThis (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuButton),
                        [safeThis] (int result)
    {
        if (safeThis == nullptr)
            return;

        auto& bar = *safeThis;
        auto& manager = bar.presets;

        switch (result)
        {
            case actionSave:
                // Preset de fábrica ou que não é mais um arquivo: Save vira Save As.
                if (manager.canSaveInPlace())
                    manager.saveInPlace();
                else if (bar.onSaveAs)
                    bar.onSaveAs();
                break;

            case actionSaveAs:     if (bar.onSaveAs) bar.onSaveAs(); break;
            case actionInit:       manager.loadInit(); break;
            case actionDelete:     if (bar.onDelete) bar.onDelete(); break;
            case actionKeepTuning: manager.setKeepTuning (! manager.getKeepTuning()); break;

            case actionOpenFolder:
            {
                const auto folder = PresetManager::getUserFolder();
                folder.createDirectory();
                folder.startAsProcess(); // abre no Explorer
                break;
            }

            case actionRefresh:    manager.refresh(); break;
            default:         break;
        }
        bar.refreshText();
    });
}
