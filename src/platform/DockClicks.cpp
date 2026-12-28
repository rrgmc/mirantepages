#include "platform/DockClicks.h"

namespace mirantepages::platform {

void DockClicks::cameToFront()
{
    m_inFront = true;
    m_waited = 0;
}

void DockClicks::leftFront()
{
    m_inFront = false;
    m_waited = 0;
}

void DockClicks::waitStarted(double now) { m_waitStart = now; }

void DockClicks::waitEnded(double now)
{
    if (m_waitStart >= 0 && now > m_waitStart)
        m_waited += now - m_waitStart;
    m_waitStart = -1;
}

bool DockClicks::clickIsInFront() const { return m_inFront && m_waited >= settleTime; }

} // namespace mirantepages::platform
