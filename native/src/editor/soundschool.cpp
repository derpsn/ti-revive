// soundschool.cpp - see soundschool.h: the lesson parser (the lessons shipped with the plug-in: soundschool_lessons.cpp).
#include "editor/soundschool.h"
#include <set>
#include <sstream>

namespace vti {

namespace {

std::string trim(const std::string &s)
{
    const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

std::vector<std::string> split(const std::string &s, char sep)
{
    std::vector<std::string> out;
    std::stringstream in(s);
    for (std::string f; std::getline(in, f, sep);)
        out.push_back(trim(f));
    if (!s.empty() && s.back() == sep)
        out.push_back("");
    return out;
}

// "52", "-3": the whole text is the number
bool whole_number(const std::string &t, int &out)
{
    if (t.empty())
        return false;
    size_t used = 0;
    try {
        out = std::stoi(t, &used);
    } catch (...) {
        return false;
    }
    return used == t.size();
}

} // namespace

std::vector<Lesson> parse_lessons(const std::string &text, std::string &err)
{
    std::vector<Lesson> out;
    std::set<std::string> ids;
    err.clear();
    auto fail = [&](int line, const std::string &why) {
        err = "line " + std::to_string(line) + ": " + why;
        return std::vector<Lesson>();
    };
    auto no_steps = [&]() { return !out.empty() && out.back().steps.empty(); };
    std::stringstream in(text);
    int n = 0;
    for (std::string line; std::getline(in, line);) {
        n++;
        line = trim(line);
        if (line.empty() || line[0] == '#')
            continue;
        const size_t sp = line.find(' ');
        const std::string kind = line.substr(0, sp);
        const std::vector<std::string> f = split(sp == std::string::npos ? "" : line.substr(sp + 1), '|');
        if (f.size() != 3 || f[0].empty() || f[1].empty() || f[2].empty())
            return fail(n, "'" + kind + "' needs three fields separated by |");
        if (kind == "lesson") {
            if (no_steps())
                return fail(n, "lesson " + out.back().id + " has no steps");
            if (!ids.insert(f[0]).second)
                return fail(n, "lesson " + f[0] + " twice");
            out.push_back({f[0], f[1], f[2], {}});
        } else if (kind == "read" || kind == "set") {
            if (out.empty())
                return fail(n, "a step before the first lesson");
            Step s{{}, f[1], f[2], {}};
            if (kind == "read" && f[0] != "-")
                for (const std::string &p : split(f[0], ','))
                    if (!p.empty())
                        s.params.push_back(p);
            if (kind == "set") {
                for (const std::string &a : split(f[0], ',')) {
                    const size_t eq = a.find('=');
                    const std::string path = trim(a.substr(0, eq)), v = eq == std::string::npos ? "" : trim(a.substr(eq + 1));
                    int value = 0;
                    if (path.empty() || !whole_number(v, value))
                        return fail(n, "'set' needs <control> = <number>, not '" + a + "'");
                    s.sets.push_back({path, value});
                    s.params.push_back(path);
                }
            }
            out.back().steps.push_back(std::move(s));
        } else // try, listen, show: not in this build; never shown as a plain text step
            return fail(n, "unknown step kind '" + kind + "'");
    }
    if (no_steps()) {
        err = "lesson " + out.back().id + " has no steps";
        return {};
    }
    return out;
}

} // namespace vti
