// Whether the desktop is there and somebody can look at it.
#pragma once

namespace Readiness
{
struct Desktop {
    bool shellRunning = false;
    bool splashShowing = false;
    bool locked = false;
};

bool canShow(const Desktop &desktop);
}
