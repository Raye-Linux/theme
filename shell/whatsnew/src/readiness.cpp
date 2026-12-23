#include "readiness.h"

bool Readiness::canShow(const Desktop &desktop)
{
    return desktop.shellRunning && !desktop.splashShowing && !desktop.locked;
}
