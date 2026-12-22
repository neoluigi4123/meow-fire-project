#pragma once
#include <cstdint>

namespace P64::User
{
    enum class EndReason : uint8_t
    {
        NONE            = 0,
        VICTORY         = 1,
        NO_MORE_HEALTH  = 2,
        NO_MORE_TIME    = 3
    };

    struct RunEndState
    {
        EndReason reason = EndReason::NONE;
        uint32_t finalScore = 0; //-> score to develop later
        float finalTime = 0.0f;
        bool transitionTriggered = false;
    };

    inline RunEndState gRunEndState = {};

    inline void resetRunEndState()
    {
        gRunEndState = {};
    }

    // Will call only once from the script handling player health and timer
    inline void triggerRunEnd(EndReason reason, uint32_t currentScore, float currentTime)
    {
        if (gRunEndState.transitionTriggered) return;
        gRunEndState.reason = reason;
        gRunEndState.finalScore = currentScore;
        gRunEndState.finalTime = currentTime;
        gRunEndState.transitionTriggered = true;
    }
}