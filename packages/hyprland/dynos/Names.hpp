// Apps have names of their own in dynOS (apps.conf), and most of them learn it from their translations. Some write the old one into the
// title of their window all the same. name-apps leaves a list, one app a line: "what its id has in it <tab> old name <tab> new name".
// Here a title gets the new one, so that the bar, the Dock and Mission Control all read it. Knows nothing of Hyprland: names-test.cpp.
#pragma once

#include <algorithm>
#include <cctype>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace Dynos {
    struct SName {
        std::string id, old, now;
    };

    inline std::string lowered(std::string_view text) {
        std::string out(text);
        std::ranges::transform(out, out.begin(), [](unsigned char c) { return std::tolower(c); });
        return out;
    }

    inline std::vector<SName> namesOf(const std::string& list) {
        std::vector<SName> out;
        std::stringstream  lines(list);
        for (std::string line; std::getline(lines, line);) {
            const auto A = line.find('\t'), B = A == std::string::npos ? A : line.find('\t', A + 1);
            if (B != std::string::npos && A > 0 && B > A + 1 && B + 1 < line.size())
                out.push_back({lowered(line.substr(0, A)), line.substr(A + 1, B - A - 1), line.substr(B + 1)});
        }
        return out;
    }

    // Only where the name stands by itself: the whole title, or its part before or after a dash. A photo or a song that is called like
    // the app keeps its name.
    inline std::string named(const std::vector<SName>& names, std::string_view app, const std::string& title) {
        if (names.empty() || app.empty() || title.empty())
            return title;
        const auto APP = lowered(app);
        for (const auto& name : names) {
            if (!APP.contains(name.id))
                continue;
            if (title == name.old)
                return name.now;
            for (const std::string_view DASH : {" - ", " – ", " — "}) {
                const auto END = std::string(DASH) + name.old, START = name.old + std::string(DASH);
                if (title.ends_with(END))
                    return title.substr(0, title.size() - name.old.size()) + name.now;
                if (title.starts_with(START))
                    return name.now + title.substr(name.old.size());
            }
        }
        return title;
    }
}
