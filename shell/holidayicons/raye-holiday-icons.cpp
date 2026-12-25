// raye-holiday-icons: on the days of christmasdates.js, one link in /run
// makes the Raye icon themes show the icons with a hat (see HOLIDAY in
// art/icons/lib.py); on any other day the link goes away. /run is empty
// after a restart, so nothing can stay behind. In any doubt: no link, the
// normal icons.
//
//   raye-holiday-icons DATES ICONS LINK [YYYYMMDD]
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>

namespace fs = std::filesystem;

// "const NAME = 20261224" of the file, the format the start screen reads too
static std::optional<int> dateOf(const fs::path &file, const std::string &name)
{
    std::ifstream in(file);
    for (std::string line; std::getline(in, line);) {
        int value = 0;
        char rest = 0;
        char found[32] = {};
        if (std::sscanf(line.c_str(), "const %31s = %8d%c", found, &value, &rest) == 2 && name == found && value >= 10000101)
            return value;
    }
    return std::nullopt;
}

static int today()
{
    const std::time_t now = std::time(nullptr);
    std::tm local = {};
    if (!localtime_r(&now, &local))
        return 0;
    return (local.tm_year + 1900) * 10000 + (local.tm_mon + 1) * 100 + local.tm_mday;
}

int main(int argc, char **argv)
{
    if (argc != 4 && argc != 5) {
        std::fprintf(stderr, "usage: raye-holiday-icons DATES ICONS LINK [YYYYMMDD]\n");
        return 2;
    }
    const fs::path icons = argv[2];
    const fs::path link = argv[3];
    const int day = argc == 5 ? std::atoi(argv[4]) : today();
    const auto first = dateOf(argv[1], "first");
    const auto last = dateOf(argv[1], "last");

    std::error_code error;
    const bool wanted = first && last && day >= *first && day <= *last && fs::is_directory(icons, error);
    const bool shown = fs::is_symlink(fs::symlink_status(link, error));
    // nothing written when nothing changes: open programs read their icons
    // again each time the folder changes
    if (wanted == shown)
        return 0;
    error.clear();
    if (wanted)
        fs::create_directory_symlink(icons, link, error);
    else
        fs::remove(link, error);
    if (error) {
        std::fprintf(stderr, "raye-holiday-icons: %s: %s\n", link.c_str(), error.message().c_str());
        return 1;
    }
    return 0;
}
