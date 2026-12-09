#ifndef WINDOW_BEHAVIOUR_H
#define WINDOW_BEHAVIOUR_H

namespace WindowBehaviour
{
    void Update(float deltaTime, bool windowOpen);
    void Reset();
    bool ShouldCloseGame();
    float GetClosedDuration();
    float GetClosedDurationLimit();
}

#endif
