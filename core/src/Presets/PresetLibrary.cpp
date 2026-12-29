#include "titan/Preset.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace titan
{
namespace
{
constexpr const char* extension = ".titan.json";

bool report (std::string* error, const std::string& message)
{
    if (error != nullptr) *error = message;
    return false;
}

/** path::string() can fail on Windows for characters outside the system code page, UTF-8 cannot. */
std::string utf8 (const std::filesystem::path& p)
{
    const auto text = p.u8string();
    return { text.begin(), text.end() };
}

std::string lower (std::string_view text)
{
    std::string result (text);
    for (auto& c : result) c = static_cast<char> (std::tolower (static_cast<unsigned char> (c)));
    return result;
}

bool readPreset (const std::filesystem::path& file, TitanPreset& result, std::string* error)
{
    std::ifstream stream (file, std::ios::binary);
    if (! stream)
        return report (error, "Cannot open " + utf8 (file));
    std::ostringstream text;
    text << stream.rdbuf();
    return TitanPreset::fromJson (text.str(), result, error);
}

/** Writes to a temporary file first, so a crash or a full disk never destroys an existing preset. */
bool writePreset (const std::filesystem::path& file, const TitanPreset& preset, std::string* error)
{
    auto temporary = file;
    temporary += ".tmp";
    {
        std::ofstream stream (temporary, std::ios::binary | std::ios::trunc);
        stream << preset.toJson();
        stream.flush();
        if (! stream)
        {
            stream.close();
            std::error_code ignored;
            std::filesystem::remove (temporary, ignored);
            return report (error, "Cannot write " + utf8 (file));
        }
    }
    std::error_code code;
    std::filesystem::rename (temporary, file, code);
    return ! code || report (error, code.message());
}
} // namespace

PresetLibrary::PresetLibrary (std::filesystem::path userDirectory) : directory (std::move (userDirectory)) { refresh(); }

void PresetLibrary::refresh()
{
    list.clear();
    for (int i = 0; i < numFactoryPresets(); ++i)
    {
        const auto p = makeFactoryPreset (i);
        list.push_back ({ p.name, p.category, i, {} });
    }
    std::error_code code;
    std::filesystem::directory_iterator item (directory, code), end;
    for (; ! code && item != end; item.increment (code))
    {
        if (! utf8 (item->path().filename()).ends_with (extension))
            continue;
        TitanPreset p;
        if (readPreset (item->path(), p, nullptr))          // damaged files are skipped, not deleted
            list.push_back ({ p.name, p.category, -1, item->path() });
    }
    std::stable_sort (list.begin() + numFactoryPresets(), list.end(), [] (const auto& a, const auto& b) { return lower (a.name) < lower (b.name); });
}

std::vector<PresetLibrary::Entry> PresetLibrary::search (std::string_view text, std::string_view category) const
{
    const auto wanted = lower (text);
    std::vector<Entry> result;
    for (const auto& e : list)
        if ((category.empty() || e.category == category) && (wanted.empty() || lower (e.name).find (wanted) != std::string::npos))
            result.push_back (e);
    return result;
}

bool PresetLibrary::load (const Entry& entry, TitanPreset& result, std::string* error) const
{
    if (entry.isFactory())
    {
        result = makeFactoryPreset (entry.factoryIndex);
        return true;
    }
    return readPreset (entry.file, result, error);
}

const PresetLibrary::Entry* PresetLibrary::findUserPreset (std::string_view name) const
{
    for (const auto& e : list)
        if (! e.isFactory() && e.name == name)
            return &e;
    return nullptr;
}

std::filesystem::path PresetLibrary::freeFileFor (const std::string& name) const
{
    // Preset names are free text; file names are not. ASCII punctuation becomes an underscore, which also
    // rules out path separators and "..". Letters of all languages (UTF-8 bytes above 127) are kept.
    std::string safe;
    for (const char c : name)
    {
        const auto byte = static_cast<unsigned char> (c);
        safe += byte >= 128 || std::isalnum (byte) || c == ' ' || c == '-' || c == '_' ? c : '_';
    }
    if (safe.empty())
        safe = "Unnamed";
    // Different names can lead to the same file ("A/B" and "A:B"). A number keeps them apart.
    for (int number = 1;; ++number)
    {
        const auto text = safe + (number > 1 ? " " + std::to_string (number) : "") + extension;
        const auto file = directory / std::filesystem::path (std::u8string (text.begin(), text.end()));
        std::error_code code;
        if (! std::filesystem::exists (file, code))
            return file;
    }
}

bool PresetLibrary::save (const TitanPreset& preset, std::string* error)
{
    if (preset.name.empty())
        return report (error, "The preset needs a name");
    std::error_code code;
    std::filesystem::create_directories (directory, code);
    if (code)
        return report (error, code.message());
    const auto* existing = findUserPreset (preset.name);
    if (! writePreset (existing != nullptr ? existing->file : freeFileFor (preset.name), preset, error))
        return false;
    refresh();
    return true;
}

bool PresetLibrary::rename (const Entry& entry, const std::string& newName, std::string* error)
{
    if (entry.isFactory())
        return report (error, "Factory presets cannot be renamed");
    if (newName.empty())
        return report (error, "The preset needs a name");
    const auto source = entry.file;                       // entry may live in the list that refresh() rebuilds
    if (newName == entry.name)
        return true;
    if (findUserPreset (newName) != nullptr)
        return report (error, "A preset with this name already exists");
    TitanPreset p;
    if (! readPreset (source, p, error))
        return false;
    p.name = newName;
    if (! writePreset (freeFileFor (newName), p, error))
        return false;
    std::error_code code;
    std::filesystem::remove (source, code);
    refresh();
    return true;
}

bool PresetLibrary::remove (const Entry& entry, std::string* error)
{
    if (entry.isFactory())
        return report (error, "Factory presets cannot be deleted");
    std::error_code code;
    if (! std::filesystem::remove (entry.file, code))
        return report (error, code ? code.message() : "The preset file no longer exists");
    refresh();
    return true;
}
} // namespace titan
