// editormodel.cpp - see editormodel.h.
#include "editormodel.h"
#include <algorithm>
#include <pugixml.hpp>

namespace vti {

static Rgba color(const pugi::xml_node &n)
{
    return {(uint8_t)n.attribute("red").as_int(), (uint8_t)n.attribute("green").as_int(),
            (uint8_t)n.attribute("blue").as_int(), (uint8_t)n.attribute("alpha").as_int(255)};
}

// A position or size in pixels, at most 16384 either way (the real window is about 1000 wide): a damaged file's
// numbers overflowed in the sums below and sized a picture of gigabytes
static int pixels(const pugi::xml_node &n, const char *name)
{
    return std::max(-16384, std::min(16384, n.attribute(name).as_int()));
}

// nesting deeper than this is not read (the real layouts are 8 levels deep; review B22: the recursion here and in
// the renderer ran until the stack ran out)
static constexpr int kMaxDepth = 64;

static void read_element(const pugi::xml_node &n, Element &e, int depth = 0)
{
    e.type = n.name();
    for (auto a : n.attributes())
        e.attr[a.name()] = a.value();
    for (auto c : n.children()) {
        std::string name = c.name();
        if (name == "BackColor")
            e.back = color(c);
        else if (name == "ForeColor")
            e.fore = color(c);
        else if (name == "Size") {
            e.x = pixels(c, "left"), e.y = pixels(c, "top");
            e.w = pixels(c, "width"), e.h = pixels(c, "height");
        } else if (c.type() == pugi::node_element && depth + 1 < kMaxDepth) {
            e.children.emplace_back();
            read_element(c, e.children.back(), depth + 1);
        }
    }
}

bool EditorLayout::load(const std::vector<uint8_t> &xml, std::string &error)
{
    *this = EditorLayout(); // a second load starts empty (review B18)
    pugi::xml_document doc;
    auto r = doc.load_buffer(xml.data(), xml.size());
    if (!r) {
        error = std::string("editor.xml: ") + r.description();
        return false;
    }
    auto root = doc.child("Editor");
    for (auto b : root.child("Bitmaps").children()) {
        bitmaps[b.name()] = b.attribute("Name").value();
        if (b.attribute("Tile").as_bool()) {
            auto in = b.child("TileInsetRect");
            tiles[b.attribute("Name").value()] = {pixels(in, "left"), pixels(in, "top"),
                                                  pixels(in, "right"), pixels(in, "bottom")};
        }
    }
    auto frame = root.child("Frame");
    width = pixels(frame, "width"), height = pixels(frame, "height");
    frame_parameter = frame.attribute("parameter").value();
    for (auto c : frame.children()) {
        if (c.type() != pugi::node_element)
            continue;
        elements.emplace_back();
        read_element(c, elements.back());
    }
    if (width <= 0 || height <= 0 || elements.empty()) {
        error = "editor.xml: no Frame";
        return false;
    }
    return true;
}

const Parameter *Conditions::find(const std::string &path) const
{
    const Parameter *p = dev_.find(path);
    return p ? p : ed_.find(path);
}

int Conditions::default_value(const std::string &path) const
{
    const Parameter *p = find(path);
    return p ? p->def : 0;
}

bool Conditions::eval(const std::string &name, const ValueFn &values, int part) const
{
    if (name.empty())
        return true;
    // conditions the original evaluates in code (not in the XML files)
    if (name == "VirusControl/Browser/Category Filter Selected")
        return values("Repository Actions/Category Filter", -1) != 0;
    if (name == "VirusControl/Browser/Category Filter Not Selected")
        return values("Repository Actions/Category Filter", -1) == 0;
    bool known = false;
    for (const RemoteDevice *d : {&ed_, &dev_}) {
        auto range = d->conditions.equal_range(name);
        for (auto it = range.first; it != range.second; ++it) {
            known = true;
            const Condition &c = it->second;
            bool r = !c.any; // "or": start false, "and": start true
            for (auto &t : c.tests) {
                const Parameter *p = find(t.param);
                int pt = p && p->part == "none" ? -1 : part;
                bool h = t.holds(values(t.param, pt));
                r = c.any ? (r || h) : (r && h);
            }
            if (c.invert)
                r = !r;
            if (r)
                return true;
        }
    }
    return !known;
}

std::vector<std::string> Conditions::inputs(const std::string &name) const
{
    std::vector<std::string> out;
    for (const RemoteDevice *d : {&ed_, &dev_}) {
        auto range = d->conditions.equal_range(name);
        for (auto it = range.first; it != range.second; ++it)
            for (auto &t : it->second.tests)
                if (std::find(out.begin(), out.end(), t.param) == out.end())
                    out.push_back(t.param);
    }
    return out;
}

} // namespace vti
