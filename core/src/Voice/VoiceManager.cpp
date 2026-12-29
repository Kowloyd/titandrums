#include "Voice/VoiceManager.h"

namespace titan
{
void VoiceManager::prepare (double sampleRate, int maxVoices)
{
    voices.assign (static_cast<std::size_t> (std::clamp (maxVoices, 1, kMaxVoices) + SpareVoices), Voice {});
    for (auto& v : voices)
        v.prepare (sampleRate);
    counter = 0;
}

int VoiceManager::numSounding() const
{
    int count = 0;
    for (const auto& v : voices)
        count += v.isActive() && ! v.isFading();
    return count;
}

Voice* VoiceManager::findFreeSlot()
{
    for (auto& v : voices)
        if (! v.isActive())
            return &v;
    return nullptr;
}

Voice* VoiceManager::chooseVictim (bool includeFading)
{
    // Lowest priority first, then released voices, then the quietest; age only breaks ties.
    Voice* victim = nullptr;
    double lowest = 0.0;
    for (auto& v : voices)
    {
        if (! v.isActive() || (v.isFading() && ! includeFading))
            continue;
        const double age = static_cast<double> (counter - v.startOrder);
        const double score = v.priority() * 1000.0 + (v.isReleasing() ? -200.0 : 0.0) + gainToDb (v.loudness() + 1e-6) - 0.05 * std::min (age, 100.0);
        if (victim == nullptr || score < lowest)
        {
            victim = &v;
            lowest = score;
        }
    }
    return victim;
}

void VoiceManager::trigger (const VoiceTrigger& t, PerformanceState& state, int polyphony, std::uint64_t hitSeed)
{
    const double* p = state.pad (t.pad);
    const int choke = static_cast<int> (p[pad::VoiceChoke]);
    const bool cutPrevious = p[pad::VoiceRetrigger] > 0.5;
    for (auto& v : voices)
        if (v.isActive())
        {
            if (choke > 0 && v.chokeGroup() == choke && v.padIndex() != t.pad)
                v.release();
            if (cutPrevious && v.padIndex() == t.pad)
                v.fadeOut();
        }

    while (numSounding() >= std::max (1, polyphony))
        chooseVictim (false)->fadeOut();

    auto* slot = findFreeSlot();
    if (slot == nullptr)                    // more than 8 steals within 4 ms: reuse the most faded voice
        slot = chooseVictim (true);
    slot->startOrder = ++counter;
    slot->start (t, state, hitSeed);
}

void VoiceManager::render (PerformanceState& state, VoiceBus& bus, int offset, int numSamples)
{
    for (auto& v : voices)
        if (v.isActive())
            v.render (state, bus, offset, numSamples);
}

void VoiceManager::releasePad (int padIndex)
{
    for (auto& v : voices)
        if (v.isActive() && v.padIndex() == padIndex)
            v.release();
}

void VoiceManager::releaseAll() { for (auto& v : voices) if (v.isActive()) v.release(); }
void VoiceManager::fadeAll()    { for (auto& v : voices) if (v.isActive()) v.fadeOut(); }
void VoiceManager::killAll()    { for (auto& v : voices) v.kill(); }
} // namespace titan
