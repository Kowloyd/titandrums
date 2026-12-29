// PRESETS page: categories, search, list, and saving, renaming and deleting of the user's own presets.
#pragma once

#include "Components/ValueBar.h"
#include "PresetGateway.h"

#include <juce_gui_basics/juce_gui_basics.h>

class PresetsPage final : public juce::Component, private juce::ListBoxModel
{
public:
    PresetsPage (PresetGateway&, std::filesystem::path userFolder);

    void refresh();                         // timer: follows the loaded preset
    void loadNeighbour (int direction);     // previous / next in the visible list
    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

    titan::PresetLibrary& getLibrary() { return library; }

private:
    int  getNumRows() override { return static_cast<int> (shown.size()); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override { load (row); }
    void returnKeyPressed (int row) override { load (row); }

    void chooseCategory (int);
    void updateList();
    void load (int row);
    void showDetails (const titan::TitanPreset&);
    void save();
    void rename();
    void remove();
    void say (const juce::String&, bool isError = false);
    void cancelConfirmation();
    const titan::PresetLibrary::Entry* selectedEntry() const;

    PresetGateway& gateway;
    titan::PresetLibrary library;
    std::vector<titan::PresetLibrary::Entry> shown;
    std::vector<std::unique_ptr<juce::TextButton>> categories;      // All, My Presets, then the ten categories
    int category = 0;
    std::string loadedName;
    bool loadedIsUser = false;

    juce::TextEditor search, nameField, authorField, notesField;
    ValueBar categoryField;
    juce::ListBox list { {}, this };
    juce::TextButton saveButton { "SAVE" }, renameButton { "RENAME" }, deleteButton { "DELETE" };
    juce::Label message;
    juce::Rectangle<int> details;
    enum class Confirm { None, Overwrite, Delete } confirm = Confirm::None;
};
