#include "Test.h"

#include <filesystem>
#include <fstream>
#include <map>
#include <set>

using namespace titan;

namespace
{
bool sameSequence (const TitanSequencerState& a, const TitanSequencerState& b)
{
    for (std::size_t p = 0; p < a.patterns.size(); ++p)
    {
        if (! (a.patterns[p].settings == b.patterns[p].settings)) return false;
        for (std::size_t l = 0; l < a.patterns[p].lanes.size(); ++l)
            if (! (a.patterns[p].lanes[l].settings == b.patterns[p].lanes[l].settings && a.patterns[p].lanes[l].steps == b.patterns[p].lanes[l].steps)) return false;
    }
    return a.scenes == b.scenes && a.chain == b.chain && a.song == b.song && a.chainLength == b.chainLength && a.songLength == b.songLength
        && a.songLoop == b.songLoop && a.songLoopStart == b.songLoopStart && a.songLoopEnd == b.songLoopEnd && a.selectedPattern == b.selectedPattern;
}
struct TemporaryDirectory
{
    std::filesystem::path path = std::filesystem::temp_directory_path() / ("titan-tests-" + std::to_string (std::chrono::steady_clock::now().time_since_epoch().count()));
    ~TemporaryDirectory() { std::error_code e; std::filesystem::remove_all (path, e); }
};
} // namespace

TEST ("presets", "at least 40 factory presets, all categories, unique names")
{
    std::set<std::string> names;
    std::map<std::string, int> perCategory;
    for (int i = 0; i < numFactoryPresets(); ++i)
    {
        const auto p = makeFactoryPreset (i);
        names.insert (p.name);
        ++perCategory[p.category];
        int hits = 0;
        for (const auto& lane : p.sequence->patterns[0].lanes) for (const auto& s : lane.steps) hits += s.enabled;
        CHECK (hits >= 4);
    }
    CHECK (names.size() >= 40);
    CHECK (perCategory.size() == 10);
    for (const auto& c : presetCategories()) CHECK (perCategory[c] >= 4);
}

TEST ("presets", "JSON round-trip is lossless")
{
    for (const int i : { 0, 13, 28, 39 })
    {
        auto original = makeFactoryPreset (i);
        original.midiControllerMap[74] = padParameter (1, pad::VoiceCutoff);
        auto& q = *original.sequence;
        q.songLoop = true; q.songLoopEnd = 2; q.selectedPattern = 3;
        q.patterns[2].lanes[3].settings = { 7, 13, StepDivision::Eighth, StepFeel::Triplet, PlayDirection::PingPong, 1.5, 3, 0.25f, 0.5f, 0.125f, 0.75f, true, true };
        applyGroove (q.patterns[2], GrooveTemplate::LaidBack, 0.5f);
        q.patterns[2].lanes[3].steps[9].genericLocks[0] = { pad::BodyModel, 2.0f };
        TitanPreset restored;
        std::string error;
        CHECK (TitanPreset::fromJson (original.toJson(), restored, &error));
        CHECK (error.empty());
        CHECK (restored.name == original.name && restored.category == original.category && restored.description == original.description);
        for (int k = 0; k < kNumParameters; ++k) CHECK_NEAR (restored[k], original[k], 1e-12 * (1.0 + std::abs (original[k])));
        CHECK (restored.midiControllerMap == original.midiControllerMap);
        CHECK (sameSequence (*restored.sequence, *original.sequence));
    }
}

TEST ("presets", "old versions migrate, newer and damaged files are refused")
{
    TitanPreset p;
    std::string error;
    CHECK (TitanPreset::fromJson (R"({"format":"titan-drums-preset","name":"Old","params":{"pad1.body.tension":0.9,"pad12.body.tension":0.8,"fx.reverb.size":0.1}})", p, &error));
    CHECK (p.name == "Old");
    CHECK_NEAR (p.pad (0, pad::BodyTension), 0.9, 1e-12);
    CHECK_NEAR (p.pad (11, pad::BodyTension), 0.8, 1e-12);
    CHECK_NEAR (p[glob::RevSize], 0.1, 1e-12);

    CHECK (! TitanPreset::fromJson (R"({"format":"titan-drums-preset","version":999,"parameters":{}})", p, &error));
    CHECK (error.find ("newer") != std::string::npos);
    CHECK (! TitanPreset::fromJson (R"({"format":"something-else","version":1,"parameters":{}})", p, &error));
    CHECK (! TitanPreset::fromJson (R"({"version":-3})", p, &error));
    CHECK (! TitanPreset::fromJson ("[]", p, &error));
    CHECK (! TitanPreset::fromJson ("{\"version\":1", p, &error));
    CHECK (p.name == "Old");                                     // failures leave the target untouched
}

TEST ("presets", "hostile values are clamped")
{
    TitanPreset p;
    CHECK (TitanPreset::fromJson (R"({"version":1,"parameters":{"master.gain":1e300,"pad01.voice.midiNote":-7,"unknown":3},
        "midiControllers":{"5":"no.such.id"},
        "sequencer":{"patterns":[{"length":100000,"lanes":[{"lane":99},{"lane":0,"pad":77,"speed":-1,"length":-4,"steps":[{"i":4000},{"i":-1},{"i":0,"ratchets":500,"velocity":9,"micro":-8}]}]}],
        "chain":[[99,-5,99],[1]],"songLoopEnd":1e18,"selectedPattern":-3}})", p));
    CHECK (p[glob::MasterGain] == 12.0);
    CHECK (p.pad (0, pad::VoiceNote) == 0.0);
    CHECK (p.midiControllerMap[5] == -1);
    const auto& s = *p.sequence;
    CHECK (s.patterns[0].settings.length == 64);
    CHECK (s.patterns[0].lanes[0].settings.pad == 15 && s.patterns[0].lanes[0].settings.length == 0);
    CHECK (s.patterns[0].lanes[0].steps[0].ratchets == 8 && s.patterns[0].lanes[0].steps[0].velocity == 1.0f);
    CHECK (s.chainLength == 1 && s.chain[0].pattern == 15 && s.chain[0].repeats == 1);
    test::Player player;
    player.engine.loadPreset (p);
    player.engine.play();
    player.run (0.5);
    CHECK (player.engine.telemetry().recoveredFaults == 0);
}

TEST ("presets", "library: save, load, search, filter, rename, delete")
{
    TemporaryDirectory folder;
    PresetLibrary library (folder.path);
    CHECK (static_cast<int> (library.entries().size()) == numFactoryPresets());
    CHECK (library.search ("titan").size() >= 1);
    CHECK (library.search ("", "Metallic").size() == 4);
    CHECK (library.search ("ANVIL", "Metallic").size() == 1);

    auto p = makeFactoryPreset (4);
    p.name = "../My: Boom / 1";
    std::string error;
    CHECK (library.save (p, &error));
    CHECK (std::distance (std::filesystem::directory_iterator (folder.path), {}) == 1);      // stayed inside the folder
    auto found = library.search ("my: boom");
    CHECK (found.size() == 1);
    TitanPreset q;
    CHECK (library.load (found[0], q) && q.name == p.name);

    CHECK (library.rename (found[0], "Second Name", &error));
    CHECK (library.search ("my: boom").empty());
    found = library.search ("second name");
    CHECK (found.size() == 1);
    p.name = "Third";
    CHECK (library.save (p));
    CHECK (! library.rename (library.search ("third")[0], "Second Name", &error));
    CHECK (library.remove (library.search ("second name")[0]));
    CHECK (library.search ("second name").empty());
    CHECK (! library.remove (library.entries()[0], &error));                                 // factory content is protected
    std::ofstream (folder.path / "broken.titan.json") << "{ nope";
    library.refresh();
    CHECK (static_cast<int> (library.entries().size()) == numFactoryPresets() + 1);
}

TEST ("presets", "names with local letters and names that collide as file names stay separate")
{
    TemporaryDirectory folder;
    PresetLibrary library (folder.path);
    const char* names[] = { "\xC5\xA0ok", "\xC4\x8Cok", "A/B", "A:B", "..", "\xC5\xBD" "estoki udar" };    // Sok, Cok with carons
    auto p = makeFactoryPreset (2);
    for (int i = 0; i < 6; ++i)
    {
        p.name = names[i];
        p[glob::Tempo] = 60 + i;
        CHECK (library.save (p));
    }
    CHECK (std::distance (std::filesystem::directory_iterator (folder.path), {}) == 6);
    PresetLibrary reopened (folder.path);
    for (int i = 0; i < 6; ++i)
    {
        const auto* e = reopened.findUserPreset (names[i]);
        TitanPreset q;
        CHECK (e != nullptr && reopened.load (*e, q) && q[glob::Tempo] == 60 + i);
    }
    CHECK (library.save (p));                                    // same name again: replaced, not duplicated
    CHECK (std::distance (std::filesystem::directory_iterator (folder.path), {}) == 6);
    CHECK (library.findUserPreset ("nothing") == nullptr);
}
