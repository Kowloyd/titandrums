// Voice allocation, stealing, choke groups and retriggering. Audio thread only after prepare().
#pragma once

#include "Voice/Voice.h"

#include <vector>

namespace titan
{
class VoiceManager
{
public:
    /** Allocates maxVoices plus spare slots in which stolen voices finish their short fade. */
    void prepare (double sampleRate, int maxVoices);
    void trigger (const VoiceTrigger&, PerformanceState&, int polyphony, std::uint64_t hitSeed);
    void render (PerformanceState&, VoiceBus&, int offset, int numSamples);

    void releasePad (int padIndex);
    void releaseAll();
    void fadeAll();
    void killAll();
    int  numSounding() const;               // without voices that are already fading out

private:
    static constexpr int SpareVoices = 8;
    Voice* findFreeSlot();
    Voice* chooseVictim (bool includeFading);

    std::vector<Voice> voices;
    std::uint64_t counter = 0;
};
} // namespace titan
