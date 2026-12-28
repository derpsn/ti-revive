#include "popupmenu.h"
#include <algorithm>

namespace vti {

PopupMenu::PopupMenu(std::vector<PopupItem> items, int checked, std::function<int(const std::string &)> text_width)
    : items_(std::move(items)), checked_(checked), text_width_(std::move(text_width))
{
    if (checked_ < 0 || checked_ >= (int)items_.size())
        checked_ = -1;
}

int PopupMenu::row_h(int i) const
{
    if (items_[i].separator)
        return themed_ ? kThemedLine : kLine;
    return themed_ ? kThemedRow : kRow;
}

void PopupMenu::layout(int per_column, int area_h, int max_w)
{
    scrolls_ = false;
    top_ = max_top_ = 0;
    const int n = (int)items_.size(), frame = 2 * (kBorder + kPad);
    // one column (no column rule, or no more entries than one column holds) that fits: the themed look
    int themed_h = 2 * kThemedFrame;
    for (auto &it : items_)
        themed_h += it.separator ? kThemedLine : kThemedRow;
    themed_ = n > 0 && (per_column <= 0 || n <= per_column) && themed_h <= area_h;
    rows_ = themed_ ? n : per_column > 0 ? std::min(per_column, n) : n;
    // a list taller than the area wraps into more columns while they fit (the original's Windows menus scroll)
    if (!themed_)
        rows_ = std::max(1, std::min(rows_, (area_h - frame) / kRow));
    const int cols = n > 0 ? (n + rows_ - 1) / rows_ : 0;
    if (per_column <= 0 && cols > 1 &&
        std::any_of(items_.begin(), items_.end(), [](const PopupItem &it) { return it.has_sub(); })) {
        layout_scrolling(area_h);
        return;
    }
    col_x_.assign(cols, 0);
    col_w_.assign(cols, 0);
    row_y_.assign(n, 0);
    int tallest = 0;
    for (int c = 0; c < cols; c++) {
        int y = themed_ ? kThemedFrame : kBorder + kPad;
        for (int i = c * rows_; i < std::min(n, (c + 1) * rows_); i++) {
            row_y_[i] = y;
            y += row_h(i);
        }
        tallest = std::max(tallest, y);
    }
    if (themed_) {
        int widest = 0;
        for (auto &it : items_)
            widest = std::max(widest, it.separator ? 0 : text_width_(it.text));
        col_x_[0] = kThemedFrame;
        col_w_[0] = kThemedTextLeft + widest + kThemedTextRight;
        width_ = 2 * kThemedFrame + col_w_[0];
        height_ = tallest + kThemedFrame;
        return;
    }
    int cx = kBorder + 1; // 1 px more on the left than inside the border, like the original
    for (int c = 0; c < cols; c++) {
        int widest = 0;
        for (int i = c * rows_; i < std::min(n, (c + 1) * rows_); i++)
            if (!items_[i].separator)
                widest = std::max(widest, text_width_(items_[i].text));
        col_x_[c] = cx;
        col_w_[c] = kTextLeft + widest + kTextRight;
        cx += col_w_[c] + (c + 1 < cols ? kSeparator : 0);
    }
    width_ = cx + kBorder;
    height_ = tallest + kBorder + kPad;
    if (cols > 1 && width_ > max_w)
        layout_scrolling(area_h);
}

void PopupMenu::layout_scrolling(int area_h)
{
    const int n = (int)items_.size(), first = kThemedFrame + kScrollBand;
    scrolls_ = themed_ = true;
    rows_ = n;
    view_rows_ = std::max(1, (area_h - 2 * first) / kThemedRow);
    int widest = 0, y = first;
    row_y_.assign(n, 0);
    for (int i = 0; i < n; i++) {
        widest = std::max(widest, items_[i].separator ? 0 : text_width_(items_[i].text));
        row_y_[i] = y;
        y += row_h(i);
    }
    col_x_.assign(1, kThemedFrame);
    col_w_.assign(1, kThemedTextLeft + widest + kThemedTextRight);
    width_ = 2 * kThemedFrame + col_w_[0];
    height_ = 2 * first + view_rows_ * kThemedRow;
    top_ = max_top_ = 0;
    while (max_top_ < n - 1 && y - row_y_[max_top_] > view_rows_ * kThemedRow)
        max_top_++;
    show_entry(checked_);
}

bool PopupMenu::scroll(int rows)
{
    const int before = top_;
    top_ = std::max(0, std::min(max_top_, top_ + rows));
    return top_ != before;
}

void PopupMenu::show_entry(int i)
{
    if (!scrolls_ || i < 0)
        return;
    if (i < top_)
        top_ = i;
    while (top_ < max_top_ && item_rect(i).h == 0)
        top_++;
}

int PopupMenu::band_at(int px, int py) const
{
    if (!scrolls_ || !contains(px, py))
        return 0;
    const int my = py - y;
    return my < kThemedFrame + kScrollBand ? -1 : my >= height_ - kThemedFrame - kScrollBand ? 1 : 0;
}

void PopupMenu::place(int ax, int ay, int area_w, int area_h)
{
    x = std::max(0, std::min(ax, area_w - width_));
    y = std::max(0, std::min(ay, area_h - height_));
}

PopupMenu::Rect PopupMenu::item_rect(int i) const
{
    if (i < 0 || i >= (int)items_.size() || rows_ <= 0)
        return {};
    const int c = i / rows_, up = scrolls_ ? row_y_[top_] - row_y_[0] : 0;
    if (scrolls_ && (i < top_ || row_y_[i] - up + row_h(i) > height_ - kThemedFrame - kScrollBand))
        return {};
    return {col_x_[c], row_y_[i] - up, col_w_[c], row_h(i)};
}

std::vector<PopupMenu::Rect> PopupMenu::set_hot(int i)
{
    std::vector<Rect> dirty;
    if (i == hot)
        return dirty;
    for (int k : {hot, i})
        if (k >= 0 && k < (int)items_.size()) {
            Rect r = item_rect(k);
            if (r.h > 0) // not one scrolled out of view
                dirty.push_back({x + r.x, y + r.y, r.w, r.h});
        }
    hot = i;
    return dirty;
}

std::vector<PopupMenu::Rect> PopupMenu::key_dirty(Key k)
{
    const int before = hot, top = top_;
    key(k);
    if (top_ != top) // every row moved
        return {bounds()};
    const int after = hot;
    hot = before;
    return set_hot(after);
}

bool PopupMenu::contains(int px, int py) const
{
    return px >= x && px < x + width_ && py >= y && py < y + height_;
}

int PopupMenu::item_at(int px, int py) const
{
    if (!contains(px, py) || rows_ <= 0)
        return -1;
    const int mx = px - x, my = py - y;
    for (int c = 0; c < columns(); c++) {
        if (mx < col_x_[c] || mx >= col_x_[c] + col_w_[c])
            continue;
        for (int i = c * rows_; i < std::min((int)items_.size(), (c + 1) * rows_); i++)
            if (const Rect r = item_rect(i); r.h > 0 && my >= r.y && my < r.y + r.h)
                return items_[i].enabled ? i : -1;
        return -1;
    }
    return -1;
}

int PopupMenu::step(int from, int dir) const
{
    const int n = (int)items_.size();
    for (int k = 1; k <= n; k++) {
        const int i = ((from + dir * k) % n + n) % n;
        if (items_[i].enabled)
            return i;
    }
    return -1;
}

void PopupMenu::key(Key k)
{
    const int n = (int)items_.size();
    if (n == 0)
        return;
    switch (k) {
    case Key::Down:
        hot = step(hot < 0 ? -1 : hot, 1);
        break;
    case Key::Up:
        hot = step(hot < 0 ? n : hot, -1);
        break;
    case Key::Home:
        hot = step(-1, 1);
        break;
    case Key::End:
        hot = step(n, -1);
        break;
    case Key::Left:
    case Key::Right: {
        if (hot < 0 || rows_ <= 0)
            break;
        const int c = hot / rows_ + (k == Key::Right ? 1 : -1);
        if (c < 0 || c >= columns())
            break;
        int i = std::min(c * rows_ + hot % rows_, n - 1); // a shorter last column: its last entry
        while (i >= c * rows_ && !items_[i].enabled)
            i--;
        if (i >= c * rows_)
            hot = i;
        break;
    }
    }
    show_entry(hot);
}

PopupCascade::PopupCascade(std::vector<PopupItem> items, int checked,
                           std::function<int(const std::string &)> text_width, int per_column, int area_w, int area_h)
    : root_(std::move(items)), text_width_(std::move(text_width)), checked_(checked), per_column_(per_column),
      area_w_(area_w), area_h_(area_h)
{
}

void PopupCascade::open_at(int ax, int ay)
{
    menus_.clear();
    from_.assign(1, -1);
    pending_ = false;
    band_ = 0;
    PopupMenu m(root_, checked_, text_width_);
    m.layout(per_column_, area_h_, area_w_);
    m.place(ax, ay, area_w_, area_h_);
    menus_.push_back(std::move(m));
}

int PopupCascade::level_at(int px, int py) const
{
    for (int l = levels() - 1; l >= 0; l--)
        if (menus_[l].contains(px, py))
            return l;
    return -1;
}

void PopupCascade::close_after(int level, std::vector<Rect> &dirty)
{
    while (levels() > level + 1) {
        dirty.push_back(menus_.back().bounds());
        menus_.pop_back();
        from_.pop_back();
    }
}

void PopupCascade::open_sub(int level, std::vector<Rect> &dirty)
{
    PopupMenu &parent = menus_[level];
    if (parent.hot < 0)
        return;
    const PopupItem &it = parent.items()[parent.hot];
    if (!it.has_sub() || !it.enabled)
        return;
    PopupMenu m(it.sub, -1, text_width_);
    m.layout(0, area_h_, area_w_ - parent.width()); // beside its parent, never over it
    // like a Windows submenu: right of the parent, its first row level with the entry; on the left when there is no
    // room on the right
    const Rect r = parent.item_rect(parent.hot);
    int x = parent.x + parent.width();
    if (x + m.width() > area_w_ && parent.x - m.width() >= 0)
        x = parent.x - m.width();
    else if (x + m.width() > area_w_) {
        // room on neither side (the original's menus are windows and may leave the editor, ours may not): the parent
        // moves left over the menus further back until both fit side by side - a submenu never covers its parent
        const int shift = std::min(parent.x, x + m.width() - area_w_);
        if (shift > 0) {
            dirty.push_back(parent.bounds());
            parent.x -= shift;
            dirty.push_back(parent.bounds());
            x -= shift;
        }
    }
    m.place(x, parent.y + r.y - (PopupMenu::kBorder + PopupMenu::kPad), area_w_, area_h_);
    dirty.push_back(m.bounds());
    from_.push_back(parent.hot);
    menus_.push_back(std::move(m));
}

PopupCascade::Result PopupCascade::choose(int level, int i)
{
    Result res;
    res.kind = Result::Chosen;
    for (int l = 1; l <= level; l++) // the submenus shown, not what the pointer crossed on its way (hover)
        res.path.push_back(from_[l]);
    res.path.push_back(i);
    for (auto &m : menus_)
        res.dirty.push_back(m.bounds());
    return res;
}

void PopupCascade::settle(int level, std::vector<Rect> &dirty)
{
    // the pointer reached a menu below the waiting change (the submenu it was heading for): the change is dropped
    // and the parent's entry of the open submenu is highlighted again
    if (!pending_ || level <= pending_level_)
        return;
    pending_ = false;
    if (pending_level_ + 1 < levels())
        for (auto &r : menus_[pending_level_].set_hot(from_[pending_level_ + 1]))
            dirty.push_back(r);
}

void PopupCascade::scroll_level(int level, int rows, std::vector<Rect> &dirty)
{
    PopupMenu &m = menus_[level];
    if (!m.scroll(rows))
        return;
    // the entry of the open or waiting submenu moved away from it
    pending_ = false;
    close_after(level, dirty);
    menus_[level].hot = menus_[level].item_at(px_, py_);
    dirty.push_back(menus_[level].bounds());
}

std::vector<PopupCascade::Rect> PopupCascade::wheel(int rows)
{
    std::vector<Rect> dirty;
    const int l = level_at(px_, py_);
    if (l >= 0)
        scroll_level(l, rows, dirty);
    return dirty;
}

std::vector<PopupCascade::Rect> PopupCascade::hover(int px, int py, long long now)
{
    std::vector<Rect> dirty;
    px_ = px, py_ = py;
    const int l = level_at(px, py), band = l < 0 ? 0 : menus_[l].band_at(px, py);
    if (band && (band != band_ || l != band_level_))
        band_next_ = now + kScrollMs;
    band_ = band;
    band_level_ = l;
    if (l < 0)
        return dirty;
    const int i = menus_[l].item_at(px, py);
    if (i < 0) // a border or a greyed entry
        return dirty;
    settle(l, dirty);
    const bool open_here = levels() > l + 1 && from_[l + 1] == i; // its submenu is the one open
    if (delay_ <= 0) {
        if (open_here)
            return dirty;
        close_after(l, dirty);
        for (auto &r : menus_[l].set_hot(i))
            dirty.push_back(r);
        open_sub(l, dirty);
        return dirty;
    }
    for (auto &r : menus_[l].set_hot(i))
        dirty.push_back(r);
    const bool change = !open_here && (levels() > l + 1 || menus_[l].items()[i].has_sub());
    if (!change) {
        if (pending_ && pending_level_ == l)
            pending_ = false; // back on the entry whose submenu is open
        return dirty;
    }
    if (!pending_ || pending_level_ != l || pending_item_ != i) { // a new entry starts the wait, moves on it do not
        pending_ = true;
        pending_level_ = l;
        pending_item_ = i;
        deadline_ = now + delay_;
    }
    return dirty;
}

std::vector<PopupCascade::Rect> PopupCascade::tick(long long now)
{
    std::vector<Rect> dirty;
    if (band_ && band_level_ < levels() && now >= band_next_) {
        band_next_ = now + kScrollMs;
        scroll_level(band_level_, band_, dirty);
    }
    if (!pending_ || now < deadline_)
        return dirty;
    pending_ = false;
    if (pending_level_ >= levels() || menus_[pending_level_].hot != pending_item_)
        return dirty;
    close_after(pending_level_, dirty);
    open_sub(pending_level_, dirty);
    return dirty;
}

PopupCascade::Result PopupCascade::click(int px, int py)
{
    Result res;
    const int l = level_at(px, py);
    if (l < 0) { // a click outside only closes the menu, like a native one
        res.kind = Result::Closed;
        for (auto &m : menus_)
            res.dirty.push_back(m.bounds());
        return res;
    }
    px_ = px, py_ = py;
    if (const int band = menus_[l].band_at(px, py)) { // an arrow row: a page on
        scroll_level(l, band * menus_[l].rows(), res.dirty);
        return res;
    }
    const int i = menus_[l].item_at(px, py);
    if (i < 0)
        return res;
    settle(l, res.dirty);
    if (menus_[l].items()[i].has_sub()) { // opens the submenu at once (if it is not open yet), chooses nothing
        pending_ = false;
        if (levels() > l + 1 && from_[l + 1] == i)
            return res;
        close_after(l, res.dirty);
        for (auto &r : menus_[l].set_hot(i))
            res.dirty.push_back(r);
        open_sub(l, res.dirty);
        return res;
    }
    return choose(l, i);
}

PopupCascade::Result PopupCascade::key(Key k)
{
    Result res;
    if (menus_.empty())
        return res;
    settle(levels(), res.dirty); // keys act on the menus shown, at once
    const int top = levels() - 1;
    // by index, not a reference: enter() pushes a submenu onto menus_, which may move every element (review B17)
    auto m = [this, top]() -> PopupMenu & { return menus_[(size_t)top]; };
    const bool sub = m().hot >= 0 && m().items()[m().hot].has_sub() && m().items()[m().hot].enabled;
    auto enter = [&]() { // opens the highlighted entry's submenu at its first entry
        open_sub(top, res.dirty);
        for (auto &r : menus_.back().key_dirty(PopupMenu::Key::Down))
            res.dirty.push_back(r);
    };
    auto move = [&](PopupMenu::Key pk) {
        for (auto &r : m().key_dirty(pk))
            res.dirty.push_back(r);
    };
    switch (k) {
    case Key::Up: move(PopupMenu::Key::Up); break;
    case Key::Down: move(PopupMenu::Key::Down); break;
    case Key::Home: move(PopupMenu::Key::Home); break;
    case Key::End: move(PopupMenu::Key::End); break;
    case Key::Right:
        if (sub)
            enter();
        else
            move(PopupMenu::Key::Right);
        break;
    case Key::Left: {
        const int before = m().hot;
        move(PopupMenu::Key::Left);
        if (m().hot == before && top > 0) // the first column: back to the parent
            close_after(top - 1, res.dirty);
        break;
    }
    case Key::Return:
        if (sub)
            enter();
        else if (m().hot >= 0 && m().items()[m().hot].enabled)
            return choose(top, m().hot);
        break;
    case Key::Escape:
        if (top > 0) {
            close_after(top - 1, res.dirty);
            break;
        }
        res.kind = Result::Closed;
        res.dirty.push_back(m().bounds());
        break;
    }
    return res;
}

std::vector<int> popup_add_path(std::vector<PopupItem> &root, const std::string &name, PopupItem entry,
                                std::map<std::string, std::vector<int>> &folders)
{
    std::vector<int> path;
    size_t from = 0;
    for (size_t slash; (slash = name.find('/', from)) != std::string::npos; from = slash + 1) {
        auto it = folders.find(name.substr(0, slash));
        if (it == folders.end()) {
            std::vector<PopupItem> *m = &root;
            for (int k : path)
                m = &(*m)[k].sub;
            m->push_back({name.substr(from, slash - from)});
            path.push_back((int)m->size() - 1);
            it = folders.emplace(name.substr(0, slash), path).first;
        }
        path = it->second;
    }
    std::vector<PopupItem> *m = &root;
    for (int k : path)
        m = &(*m)[k].sub;
    entry.text = name.substr(from);
    m->push_back(std::move(entry));
    path.push_back((int)m->size() - 1);
    return path;
}

} // namespace vti
