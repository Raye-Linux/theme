/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <vector>

namespace Raye::Icons
{
//* the distance of each pixel to the nearest one that is set, `w` pixels in a row
std::vector<float> distanceTo(const std::vector<char> &set, int w, int h);
}
