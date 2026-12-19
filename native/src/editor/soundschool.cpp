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
        if (kind == "listen") { // one field: the whole rest of the line
            const std::string what = sp == std::string::npos ? "" : trim(line.substr(sp + 1));
            if (out.empty() || out.back().steps.empty())
                return fail(n, "'listen' needs a step before it");
            if (what.empty())
                return fail(n, "'listen' needs a text");
            if (!out.back().steps.back().listen.empty())
                return fail(n, "a second 'listen' for one step");
            out.back().steps.back().listen = what;
            continue;
        }
        const std::vector<std::string> f = split(sp == std::string::npos ? "" : line.substr(sp + 1), '|');
        if (f.size() != 3 || f[0].empty() || f[1].empty() || f[2].empty())
            return fail(n, "'" + kind + "' needs three fields separated by |");
        if (kind == "lesson") {
            if (no_steps())
                return fail(n, "lesson " + out.back().id + " has no steps");
            if (!ids.insert(f[0]).second)
                return fail(n, "lesson " + f[0] + " twice");
            out.push_back({f[0], f[1], f[2], {}});
        } else if (kind == "read" || kind == "set" || kind == "try" || kind == "show") {
            if (out.empty())
                return fail(n, "a step before the first lesson");
            Step s;
            s.title = f[1], s.text = f[2];
            s.kind = kind == "set" ? Step::Set : kind == "try" ? Step::Try : kind == "show" ? Step::Show : Step::Read;
            if (kind == "try") { // one control: its progress is about one range
                if (f[0] == "-" || f[0].find(',') != std::string::npos)
                    return fail(n, "'try' needs one control");
                s.params.push_back(f[0]);
            }
            if (kind == "show") {
                const size_t eq = f[0].find('='), gt = f[0].find('>');
                const std::string path = trim(f[0].substr(0, eq));
                if (eq == std::string::npos || gt == std::string::npos || gt < eq || path.empty() || path == "-" ||
                    !whole_number(trim(f[0].substr(eq + 1, gt - eq - 1)), s.show_from) ||
                    !whole_number(trim(f[0].substr(gt + 1)), s.show_to) || s.show_from == s.show_to)
                    return fail(n, "'show' needs <control> = <from> > <to>, not '" + f[0] + "'");
                s.params.push_back(path);
            }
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
        } else
            return fail(n, "unknown step kind '" + kind + "'");
    }
    if (no_steps()) {
        err = "lesson " + out.back().id + " has no steps";
        return {};
    }
    return out;
}

} // namespace vti
