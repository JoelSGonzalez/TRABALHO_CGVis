#ifndef WINDOW_BEHAVIOUR_H
#define WINDOW_BEHAVIOUR_H

namespace WindowBehaviour
{
    void Update(float deltaTime, bool windowOpen);
    void Reset();
    float GetClosedDuration();
    float GetClosedDurationLimit();
}

#endif
