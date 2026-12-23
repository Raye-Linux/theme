// Runs the bar in a process of its own. A bar that is killed cannot give
// the Esc key back, and Esc would then do nothing in any program until the
// person signs out: the process that waits does it instead.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <functional>

// Call it before Qt starts. What run returns, or 1 after calling
// afterCrash when the process was killed.
int runWatched(const std::function<int()> &run, const std::function<void()> &afterCrash);
