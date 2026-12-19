// stripcache.h - the Modern skin's pictures kept as bitmaps (modernvector.cpp). The skin draws every picture as
// vector shapes; doing that for every repaint cost about ten times the original's bitmap copies (E658), which
// showed as hitches while dragging a knob. A knob's frame, a value's text, a menu's ground is drawn once per
// size and place on the pixel grid and copied from then on - like the original's PNG strips, but made from the
// skin's own drawing code at the editor's scale.
#pragma once
#include <algorithm>
#include <cstddef>
#include <list>
#include <map>
#include <tuple>

namespace vti {

// the frame of a strip of `frames` pictures, each h high, that the source row sy lies in (Canvas::blit's sy)
inline int strip_frame(int sy, int h, int frames) { return std::clamp(sy / h, 0, frames - 1); }

// What makes a kept picture the same picture: the drawing; its frame (a sized drawing's width); the editor's
// scale in thousandths; the fraction of a device pixel it starts at, x and y in sixteenths (at 125 % a knob at
// x = 101 starts a quarter pixel in, and a copy drawn for a whole pixel would be blurred there); a sized
// drawing's height; whether it is kept for the window (Linux: an X pixmap) or for an offscreen picture.
// (Text is never kept: it is drawn live, modernvector.cpp.)
using StripKey = std::tuple<const void *, int, int, int, int, int, bool>;

// the pictures, least recently used ones dropped over `budget` bytes
template <class T> class StripCache {
public:
    explicit StripCache(size_t budget) : budget_(budget) {}
    T *find(const StripKey &k) // nullptr: not kept
    {
        auto it = kept_.find(k);
        if (it == kept_.end())
            return nullptr;
        used_.splice(used_.begin(), used_, it->second.at);
        return &it->second.v;
    }
    T *put(const StripKey &k, T v, size_t bytes)
    {
        drop(kept_.find(k));
        auto it = kept_.emplace(k, Entry{std::move(v), bytes, {}}).first;
        used_.push_front(&it->first);
        it->second.at = used_.begin();
        bytes_ += bytes;
        trim();
        return &it->second.v;
    }
    // another budget (the open editors share one): over a smaller one the least recently used go at once
    void set_budget(size_t budget)
    {
        if (budget == budget_)
            return;
        budget_ = budget;
        trim();
    }
    void clear() { kept_.clear(), used_.clear(), bytes_ = 0; }
    size_t bytes() const { return bytes_; }
    size_t size() const { return kept_.size(); }

private:
    struct Entry {
        T v;
        size_t bytes;
        typename std::list<const StripKey *>::iterator at;
    };
    void trim()
    {
        while (bytes_ > budget_ && kept_.size() > 1) // (the one just drawn stays, whatever its size)
            drop(kept_.find(*used_.back()));
    }
    void drop(typename std::map<StripKey, Entry>::iterator it)
    {
        if (it == kept_.end())
            return;
        bytes_ -= it->second.bytes;
        used_.erase(it->second.at);
        kept_.erase(it);
    }
    std::map<StripKey, Entry> kept_;
    std::list<const StripKey *> used_; // most recently used first (a map's keys stay where they are)
    size_t budget_, bytes_ = 0;
};

} // namespace vti
