#include "Test.h"

#include "Utilities/Json.h"

#include <limits>
#include <set>

using namespace titan;

TEST ("unit", "registry matches the enums and all IDs are unique")
{
    const auto& r = ParameterRegistry::get();
    CHECK (r.size() == kNumParameters);
    std::set<std::string> ids;
    for (const auto& p : r.all())
    {
        ids.insert (p.id);
        CHECK (r.find (p.id) == p.index);
        CHECK (p.minimum < p.maximum);
        CHECK (p.defaultValue >= p.minimum && p.defaultValue <= p.maximum);
        CHECK (p.scale == ParameterScale::Linear || p.minimum > 0.0);
        if (p.type == ParameterType::Choice)
            CHECK (p.choices.size() == static_cast<std::size_t> (p.maximum) + 1);
    }
    CHECK (static_cast<int> (ids.size()) == kNumParameters);
    CHECK (r[padParameter (2, pad::BodyTension)].id == "pad03.body.tension");
    CHECK (r[padParameter (15, pad::envelope (3, env::Shape))].id == "pad16.env4.shape");
    CHECK (r[glob::RevSize].id == "fx.reverb.size");
    CHECK (r[glob::matrixParam (15, matrix::Pad)].id == "matrix16.pad");
    CHECK (r[glob::morphParam (3, morph::VoiceDriveTarget)].id == "morph.destruction.distortion");
    CHECK (r[glob::fxOrder (9)].id == "fx.order10");
    CHECK (r.find ("no.such.parameter") == -1);
}

TEST ("unit", "normalisation and text conversion round-trip")
{
    for (const auto& p : ParameterRegistry::get().all())
    {
        for (const double n : { 0.0, 0.13, 0.5, 0.77, 1.0 })
        {
            const double value = p.fromNormalised (n);
            CHECK (value >= p.minimum && value <= p.maximum);
            CHECK_NEAR (p.fromNormalised (p.toNormalised (value)), value, 1e-9 * (1.0 + std::abs (value)));
        }
        if (p.type != ParameterType::Float)
            CHECK (p.fromText (p.toText (p.defaultValue)) == p.defaultValue);
    }
}

TEST ("unit", "invalid values never enter the parameter state")
{
    TitanParameterState state;
    state.set (glob::MasterGain, std::numeric_limits<double>::quiet_NaN());
    CHECK (state.get (glob::MasterGain) == 0.0);
    state.set (glob::MasterGain, 1e9);
    CHECK (state.get (glob::MasterGain) == 12.0);
    state.set (glob::SeqMode, 1.4);
    CHECK (state.get (glob::SeqMode) == 1.0);
    state.set (-1, 1.0);
    state.set (kNumParameters, 1.0);
}

TEST ("unit", "json parser accepts valid and rejects broken documents")
{
    Json j;
    std::string error;
    CHECK (Json::parse (R"({"a":[1,-2.5e3,true,null,"x\n\u0107\ud83d\ude00"],"b":{}})", j, error));
    CHECK (j.at ("a").items()[1].asNumber() == -2500.0);
    CHECK (j.at ("a").items()[4].asString() == "x\n\xC4\x87\xF0\x9F\x98\x80");
    Json again;
    CHECK (Json::parse (j.dump(), again, error));
    CHECK (again.dump() == j.dump());
    for (const char* bad : { "", "{", "[1,]", "{\"a\"1}", "nul", "\"open", "[1] 2", "1e999", "--1", "\"\\ud800x\"", "{\"a\":\"\\u12\"}" })
        CHECK (! Json::parse (bad, j, error));
    CHECK (! Json::parse (std::string (100000, '['), j, error));
}
