#include "PresetsPage.h"

#include "Themes/TitanLook.h"

using namespace titan;

namespace
{
juce::String text (const std::string& s) { return juce::String::fromUTF8 (s.data(), static_cast<int> (s.size())); }
} // namespace

PresetsPage::PresetsPage (PresetGateway& g, std::filesystem::path folder) : gateway (g), library (std::move (folder))
{
    const auto addCategory = [this] (const juce::String& name)
    {
        const int index = static_cast<int> (categories.size());
        auto b = std::make_unique<juce::TextButton> (name);
        b->onClick = [this, index] { chooseCategory (index); };
        addAndMakeVisible (*b);
        categories.push_back (std::move (b));
    };
    addCategory ("All");
    addCategory ("My Presets");
    juce::StringArray names;
    for (const auto& c : presetCategories()) { addCategory (text (c)); names.add (text (c)); }
    categoryField.configureChoices ("Category", names);

    search.setTextToShowWhenEmpty ("Search", TitanLook::metal.darker (0.3f));
    search.setTitle ("Search");
    search.onTextChange = [this] { updateList(); };
    nameField.setTitle ("Name");
    authorField.setTitle ("Author");
    notesField.setTitle ("Notes");
    notesField.setMultiLine (true, true);
    notesField.setReturnKeyStartsNewLine (true);
    for (auto* field : { &search, &nameField, &authorField, &notesField })
    {
        field->setFont (juce::Font (juce::FontOptions (15.0f)));
        field->setInputRestrictions (field == &notesField ? 500 : 60);
        addAndMakeVisible (field);
    }
    for (auto* field : { &search, &nameField, &authorField })
        field->setJustification (juce::Justification::centredLeft);
    nameField.onTextChange = [this] { cancelConfirmation(); };
    addAndMakeVisible (categoryField);

    list.setRowHeight (27);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colour (0xff0f1011));
    list.setTitle ("Presets");
    addAndMakeVisible (list);

    saveButton.onClick = [this] { save(); };
    renameButton.onClick = [this] { rename(); };
    deleteButton.onClick = [this] { remove(); };
    for (auto* b : { &saveButton, &renameButton, &deleteButton })
        addAndMakeVisible (b);
    message.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (message);
    chooseCategory (0);
}

void PresetsPage::visibilityChanged()
{
    if (! isVisible())
        return;
    cancelConfirmation();
    library.refresh();                                    // another instance may have saved something
    updateList();
}

void PresetsPage::chooseCategory (int index)
{
    category = index;
    for (int i = 0; i < static_cast<int> (categories.size()); ++i)
        categories[static_cast<std::size_t> (i)]->setToggleState (i == index, juce::dontSendNotification);
    updateList();
}

void PresetsPage::updateList()
{
    const auto wanted = category >= 2 ? presetCategories()[static_cast<std::size_t> (category - 2)] : std::string();
    shown = library.search (search.getText().toStdString(), wanted);
    if (category == 1)
        std::erase_if (shown, [] (const auto& e) { return e.isFactory(); });
    list.updateContent();
    loadedName.clear();                                   // refresh() selects the row again
    list.repaint();
}

void PresetsPage::refresh()
{
    const auto name = gateway.currentPresetName();
    if (name == loadedName)
        return;
    loadedName = name;
    const auto same = [&] (const auto& e) { return e.name == name && e.isFactory() != loadedIsUser; };
    auto it = std::find_if (shown.begin(), shown.end(), same);
    if (it == shown.end())
        it = std::find_if (shown.begin(), shown.end(), [&] (const auto& e) { return e.name == name; });
    if (it != shown.end())
    {
        loadedIsUser = ! it->isFactory();
        list.selectRow (static_cast<int> (std::distance (shown.begin(), it)));
    }
    else
        list.deselectAllRows();
    showDetails (gateway.currentPreset());
}

void PresetsPage::showDetails (const TitanPreset& p)
{
    nameField.setText (text (p.name), juce::dontSendNotification);
    authorField.setText (text (p.author), juce::dontSendNotification);
    notesField.setText (text (p.description), juce::dontSendNotification);
    const auto& names = presetCategories();
    const auto it = std::find (names.begin(), names.end(), p.category);
    categoryField.show (it == names.end() ? 0.0 : static_cast<double> (std::distance (names.begin(), it)));
    const bool own = library.findUserPreset (p.name) != nullptr;
    renameButton.setEnabled (own);
    deleteButton.setEnabled (own);
}

void PresetsPage::load (int row)
{
    if (row < 0 || row >= getNumRows())
        return;
    cancelConfirmation();
    TitanPreset p;
    std::string error;
    const auto entry = shown[static_cast<std::size_t> (row)];
    if (! library.load (entry, p, &error))
    {
        say (text (error), true);
        return;
    }
    loadedIsUser = ! entry.isFactory();
    gateway.loadPreset (p);
    loadedName.clear();
    refresh();
    say ({});
}

void PresetsPage::loadNeighbour (int direction)
{
    if (shown.empty())
        return;
    const auto name = gateway.currentPresetName();
    const auto it = std::find_if (shown.begin(), shown.end(), [&] (const auto& e) { return e.name == name; });
    const int count = getNumRows();
    const int row = it == shown.end() ? (direction > 0 ? 0 : count - 1)
                                      : (static_cast<int> (std::distance (shown.begin(), it)) + direction + count) % count;
    load (row);
}

const PresetLibrary::Entry* PresetsPage::selectedEntry() const { return library.findUserPreset (loadedName); }

void PresetsPage::cancelConfirmation()
{
    confirm = Confirm::None;
    saveButton.setButtonText ("SAVE");
    deleteButton.setButtonText ("DELETE");
}

void PresetsPage::save()
{
    const auto name = nameField.getText().trim().toStdString();
    if (name.empty())
    {
        say ("Give the preset a name first.", true);
        return;
    }
    if (library.findUserPreset (name) != nullptr && confirm != Confirm::Overwrite)
    {
        cancelConfirmation();
        confirm = Confirm::Overwrite;
        saveButton.setButtonText ("REPLACE?");
        say ("You already have a preset with this name. Press again to replace it.");
        return;
    }
    cancelConfirmation();
    auto p = gateway.currentPreset();
    p.name = name;
    p.author = authorField.getText().trim().toStdString();
    if (p.author == "TITAN Factory")                      // a changed factory sound belongs to its new author
        p.author.clear();
    p.description = notesField.getText().toStdString();
    p.category = presetCategories()[static_cast<std::size_t> (juce::roundToInt (categoryField.getValue()))];
    std::string error;
    if (! library.save (p, &error))
    {
        say (text (error), true);
        return;
    }
    loadedIsUser = true;
    gateway.loadPreset (p);                               // the session now carries the new name
    updateList();
    refresh();
    say ("Saved.");
}

void PresetsPage::rename()
{
    cancelConfirmation();
    const auto* entry = selectedEntry();
    if (entry == nullptr)
        return;
    const auto name = nameField.getText().trim().toStdString();
    std::string error;
    if (! library.rename (*entry, name, &error))
    {
        say (text (error), true);
        return;
    }
    auto p = gateway.currentPreset();
    p.name = name;
    gateway.loadPreset (p);
    updateList();
    refresh();
    say ("Renamed.");
}

void PresetsPage::remove()
{
    const auto* entry = selectedEntry();
    if (entry == nullptr)
        return;
    if (confirm != Confirm::Delete)
    {
        cancelConfirmation();
        confirm = Confirm::Delete;
        deleteButton.setButtonText ("SURE?");
        say ("The preset file will be deleted. Press again to confirm.");
        return;
    }
    cancelConfirmation();
    const auto copy = *entry;
    std::string error;
    if (! library.remove (copy, &error))
    {
        say (text (error), true);
        return;
    }
    updateList();
    refresh();
    say ("Deleted. The sound stays loaded until you choose another one.");
}

void PresetsPage::say (const juce::String& s, bool isError)
{
    message.setColour (juce::Label::textColourId, isError ? juce::Colour (0xffff8a7a) : TitanLook::metal.brighter (0.2f));
    message.setText (s, juce::dontSendNotification);
}

void PresetsPage::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= getNumRows())
        return;
    const auto& e = shown[static_cast<std::size_t> (row)];
    auto area = juce::Rectangle<int> (width, height).reduced (3, 1);
    if (selected)
    {
        g.setColour (TitanLook::backlight.withAlpha (0.28f));
        g.fillRoundedRectangle (area.toFloat(), 3.0f);
        g.setColour (TitanLook::accent);
        g.fillRect (area.withWidth (2));
    }
    area.reduce (12, 0);
    g.setFont (juce::Font (juce::FontOptions (12.5f)));
    g.setColour (TitanLook::metal);
    g.drawText (text (e.category), area.removeFromRight (150), juce::Justification::centredLeft, true);
    g.setColour (TitanLook::accent);
    g.drawText (e.isFactory() ? "" : "MINE", area.removeFromRight (50), juce::Justification::centredLeft, false);
    g.setFont (juce::Font (juce::FontOptions (15.0f)));
    g.setColour (selected ? TitanLook::accent : juce::Colours::white.withAlpha (0.9f));
    g.drawText (text (e.name), area, juce::Justification::centredLeft, true);
}

void PresetsPage::paint (juce::Graphics& g)
{
    const auto area = details.toFloat();
    g.setColour (TitanLook::panel.withAlpha (0.55f));
    g.fillRoundedRectangle (area, 5.0f);
    g.setColour (TitanLook::edge.withAlpha (0.7f));
    g.drawRoundedRectangle (area.reduced (0.5f), 5.0f, 1.0f);
    g.setColour (TitanLook::accent);
    g.setFont (juce::Font (juce::FontOptions (12.5f, juce::Font::bold)));
    g.drawText ("CURRENT PRESET", details.reduced (14, 0).withHeight (32), juce::Justification::centredLeft, false);
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.setColour (TitanLook::metal);
    const std::pair<const char*, const juce::Component*> labels[] = { { "Name", &nameField }, { "Author", &authorField }, { "Notes", &notesField } };
    for (const auto& [label, field] : labels)
        g.drawText (label, field->getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft, false);
}

void PresetsPage::resized()
{
    auto area = getLocalBounds().withTrimmedTop (4);
    auto left = area.removeFromLeft (190);
    const int height = juce::jmin (46, left.getHeight() / static_cast<int> (categories.size()));
    for (auto& b : categories)
        b->setBounds (left.removeFromTop (height));
    area.removeFromLeft (8);
    details = area.removeFromRight (330);
    area.removeFromRight (12);
    search.setBounds (area.removeFromTop (32));
    area.removeFromTop (8);
    list.setBounds (area);

    auto d = details.reduced (14, 0).withTrimmedTop (50).withTrimmedBottom (12);
    nameField.setBounds (d.removeFromTop (30));
    d.removeFromTop (12);
    categoryField.setBounds (d.removeFromTop (30));
    d.removeFromTop (28);
    authorField.setBounds (d.removeFromTop (30));
    d.removeFromTop (28);
    notesField.setBounds (d.removeFromTop (150));
    d.removeFromTop (12);
    saveButton.setBounds (d.removeFromTop (46).expanded (4, 0));
    auto row = d.removeFromTop (42).expanded (4, 0);
    renameButton.setBounds (row.removeFromLeft (row.getWidth() / 2));
    deleteButton.setBounds (row);
    d.removeFromTop (8);
    message.setBounds (d);
}
