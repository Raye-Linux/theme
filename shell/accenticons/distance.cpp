/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "distance.h"

#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <limits>

namespace Raye::Icons
{
// Felzenszwalb's way
std::vector<float> distanceTo(const std::vector<char> &set, int w, int h)
{
    constexpr float far = 1e9F;
    std::vector<float> grid(set.size());
    for (size_t i = 0; i < set.size(); ++i)
        grid[i] = set[i] ? 0 : far;
    std::vector<int> v(size_t(std::max(w, h)));
    std::vector<float> z(v.size() + 1), out(v.size());
    const auto pass = [&v, &z, &out](std::vector<float> &f) {
        const int n = int(f.size());
        int k = 0;
        z[0] = -std::numeric_limits<float>::infinity();
        z[1] = std::numeric_limits<float>::infinity();
        for (int q = 1; q < n; ++q) {
            const auto meet = [&](int p) { return ((f[q] + float(q) * q) - (f[p] + float(p) * p)) / (2.0F * (q - p)); };
            float s = meet(v[k]);
            while (s <= z[k])
                s = meet(v[--k]);
            v[++k] = q;
            z[k] = s;
            z[k + 1] = std::numeric_limits<float>::infinity();
        }
        for (int q = 0, i = 0; q < n; ++q) {
            while (z[i + 1] < q)
                ++i;
            out[q] = float(q - v[i]) * (q - v[i]) + f[v[i]];
        }
        std::copy_n(out.begin(), n, f.begin());
    };
    std::vector<float> line(h);
    for (int x = 0; x < w; ++x) {
        for (int y = 0; y < h; ++y)
            line[y] = grid[size_t(y) * w + x];
        pass(line);
        for (int y = 0; y < h; ++y)
            grid[size_t(y) * w + x] = line[y];
    }
    line.resize(w);
    for (int y = 0; y < h; ++y) {
        std::copy_n(grid.begin() + qsizetype(y) * w, w, line.begin());
        pass(line);
        std::copy_n(line.begin(), w, grid.begin() + qsizetype(y) * w);
    }
    for (float &d : grid)
        d = std::sqrt(d);
    return grid;
}
}
