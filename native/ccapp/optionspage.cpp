// optionspage.cpp - see optionspage.h.
#include "optionspage.h"
#include "access/library.h"
#include "cc/diag.h"
#include "cc/settings.h"
#include "cc/optionslayout.h"
#include "cc/updatecheck.h"
#include "vstgui/lib/controls/cbuttons.h"
#include "vstgui/lib/controls/ctextlabel.h"
#include "vstgui/lib/controls/icontrollistener.h"
#include "vstgui/lib/controls/cscrollbar.h"
#include "vstgui/lib/cfileselector.h"
#include "vstgui/lib/cframe.h"
#include "vstgui/lib/cscrollview.h"
#include <algorithm>
#include <string>
#include <vector>

using namespace VSTGUI;

namespace tirevive {
namespace {

const CColor kBack(43, 43, 43), kText(230, 230, 230), kDim(160, 160, 160), kAccent(240, 170, 60);
constexpr CCoord W = kOptionsWidth, M = 20;

// the library folders block under the options (#76): where libraries are saved, and up to kMaxFolders more places
// the plug-in loads them from ("More Libraries"); settings lines library-store and library-folder-1.. (access/library.h)
constexpr int kMaxFolders = 5;
constexpr CCoord kLineH = 24, kLibsH = 24 + 34 + kLineH + 22 + kMaxFolders * kLineH + 34;

vti::cc::OptionsLayout layout()
{
    return vti::cc::options_layout((int)vti::cc::plugin_options().size(), (int)kOptionsMaxHeight, (int)kLibsH);
}
enum Tag { kBack_ = 1, kChooseStore, kResetStore, kAddFolder, kFirstRemove = 50, kFirstOption = 100 };

std::vector<std::string> more_folders()
{
    std::vector<std::string> f;
    for (int i = 1;; i++) {
        std::string d = vti::cc::setting("library-folder-" + std::to_string(i));
        if (d.empty())
            return f;
        f.push_back(d);
    }
}

// writes the list as library-folder-1..n without gaps (the plug-in stops at the first missing number)
bool save_more_folders(const std::vector<std::string> &f, std::string &err)
{
    vti::cc::Settings ch;
    for (size_t i = 0; i <= f.size() || i < (size_t)kMaxFolders; i++)
        ch["library-folder-" + std::to_string(i + 1)] = i < f.size() ? f[i] : "";
    return vti::cc::set_settings(ch, err);
}

class OptionsPage : public CViewContainer, public IControlListener {
public:
    explicit OptionsPage(std::function<void()> back)
        : CViewContainer(CRect(0, 0, W, layout().height)), back_(std::move(back))
    {
        setBackgroundColor(kBack);
        build();
    }

    void activate(bool on)
    {
        setVisible(on);
        if (on) {
            message_->setText("");
            refresh();
        }
    }

    void valueChanged(CControl *c) override
    {
        if (c->getTag() == kBack_) {
            if (c->getValue() >= 0.5f)
                back_();
            return;
        }
        if (c->getTag() < kFirstOption) {
            if (c->getValue() >= 0.5f)
                library_button(c->getTag());
            return;
        }
        const auto &opts = vti::cc::plugin_options();
        const int i = c->getTag() - kFirstOption;
        if (i < 0 || i >= (int)opts.size())
            return;
        const bool on = c->getValue() >= 0.5f;
        std::string err;
        const std::string name = opts[(size_t)i].name;
        const bool update = name == "update-check" || name == "update-check-rc"; // the Control Center's own job
        if (!vti::cc::set_plugin_option(opts[(size_t)i].name, on, err))
            message_->setText(("Not changed: " + err).c_str());
        else if (name == "update-check-rc") // #71
            message_->setText(!vti::cc::plugin_option("update-check")
                                  ? "Include test builds: only with \"Check for updates\" on."
                                  : on ? "Include test builds: on - checking now."
                                       : "Include test builds: off - checking now for the newest final release.");
        else if (update)
            message_->setText(on ? "Check for updates: on - checking now, then once a day when the Control Center opens."
                                 : "Check for updates: off - nothing is asked any more.");
        else if (std::string(opts[(size_t)i].name) == "free-midi-in") // #64/#65: the broker reads it at open + session end
#ifdef __linux__
            message_->setText(on ? "Keys and MIDI In play the Virus: on (Panel as MIDI controller off) - from the end of "
                                   "the next TI Revive session (close the DAW); at plug-in and login too if install.sh "
                                   "set it up."
                                 : "Keys and MIDI In play the Virus: off - Linux takes the Virus back after the next session.");
#else
            message_->setText(on ? "Keys and MIDI In play the Virus: on (Panel as MIDI controller off) - from the end of "
                                   "the next TI Revive session, and while only the MIDI ports are used."
                                 : "Keys and MIDI In play the Virus: off - from the next start of TI Revive's service.");
#endif
        else if (std::string(opts[(size_t)i].name) == "midi-signin") // #65: the port helper reads it at sign-in
            message_->setText(on ? "MIDI ports from sign-in: on - from the next sign-in (sign out and in, or restart)."
                                 : "MIDI ports from sign-in: off - from the next sign-in.");
        else if (std::string(opts[(size_t)i].name) == "ctrl-cc") // #70: the broker reads it when it starts
            message_->setText(on ? "Panel as MIDI controller: on - from the next sign-in (sign out and in, or restart); "
                                   "TI Revive's service then runs the whole time."
                                 : "Panel as MIDI controller: off - from the next sign-in (sign out and in, or restart).");
        else if (vti::cc::option_applies_at_once(opts[(size_t)i].name))
            message_->setText((std::string(opts[(size_t)i].title) + (on ? ": on" : ": off") +
                               " - TI Revive's service picks it up within a few seconds.")
                                  .c_str());
        else
            message_->setText((std::string(opts[(size_t)i].title) + (on ? ": on" : ": off") +
                               " - from the next start of the plug-in (reload it or restart the DAW).")
                                  .c_str());
        if (update && (on || name == "update-check-rc")) // does nothing while the update check is off
            vti::cc::start_update_check_if_due(true);
        refresh();
    }

private:
    std::function<void()> back_;
    std::vector<CCheckBox *> boxes_;
    CTextLabel *message_ = nullptr;
    CTextLabel *store_ = nullptr;
    std::vector<CTextLabel *> folders_;
    std::vector<CTextButton *> removes_;
    CTextButton *add_ = nullptr;
    CCoord rows_y_ = 0; // the first More Libraries row's top in the list

    // a folder from the system's folder dialog; `done` gets it (not called when cancelled)
    void pick_folder(const char *title, std::function<void(const std::string &)> done)
    {
        auto sel = owned(CNewFileSelector::create(getFrame(), CNewFileSelector::kSelectDirectory));
        if (!sel) {
            message_->setText("No folder dialog on this system.");
            return;
        }
        sel->setTitle(title);
        sel->setInitialDirectory(vti::library_dir().c_str());
        sel->run([done](CNewFileSelector *s) {
            if (s->getNumSelectedFiles())
                done(s->getSelectedFile(0));
        });
    }

    // the status line after a change: `what` happened, or why not (`err`)
    void said(bool ok, const std::string &what, const std::string &err)
    {
        message_->setText((ok ? what + " - from the next start of the plug-in." : "Not changed: " + err).c_str());
        refresh();
    }

    // the folder dialogs may answer after this returns (asynchronous on some systems): their callbacks own their data
    void library_button(int tag)
    {
        std::string err;
        if (tag == kChooseStore)
            pick_folder("Folder to save libraries in", [this](const std::string &d) {
                std::string e;
                said(vti::cc::set_settings({{"library-store", d}}, e), "Libraries are saved in \"" + d + "\"", e);
            });
        else if (tag == kResetStore)
            said(vti::cc::set_settings({{"library-store", ""}}, err), "Libraries are saved in Documents again", err);
        else if (tag == kAddFolder)
            pick_folder("Folder with more libraries", [this](const std::string &d) {
                auto f = more_folders();
                if (std::find(f.begin(), f.end(), d) != f.end() || (int)f.size() >= kMaxFolders)
                    return;
                f.push_back(d);
                std::string e;
                said(save_more_folders(f, e), "\"" + d + "\" added to More Libraries", e);
            });
        else if (tag >= kFirstRemove && tag < kFirstRemove + kMaxFolders) {
            auto f = more_folders();
            const size_t i = (size_t)(tag - kFirstRemove);
            if (i >= f.size())
                return;
            const std::string d = f[i];
            f.erase(f.begin() + (long)i);
            said(save_more_folders(f, err), "\"" + d + "\" removed from More Libraries", err);
        }
    }

    CTextLabel *path_label(CViewContainer *parent, const CRect &r)
    {
        auto *l = new CTextLabel(r);
        l->setFontColor(kText);
        l->setFont(kNormalFontSmall);
        l->setHoriAlign(kLeftText);
        l->setTransparency(true);
        l->setTextTruncateMode(CTextLabel::kTruncateHead); // the folder's own name is at the end: keep it
        parent->addView(l);
        return l;
    }

    // the library folders block at `y` in the list (#76)
    void build_libraries(CViewContainer *list, CCoord y)
    {
        auto bold = makeOwned<CFontDesc>(*kNormalFont);
        bold->setStyle(kBoldFace);
        text(list, CRect(M, y, W - M - 16, y + 22), kText, bold)->setText("Library folders");
        y += 24;
        text(list, CRect(M, y, W - M - 16, y + 32), kDim, kNormalFontSmall)
            ->setText("Where the plug-in saves libraries (imports, Create Empty Library), and more folders it lists "
                      "under \"More Libraries\". The Documents folder stays listed when you save elsewhere.");
        y += 34;
        const CCoord bx = W - M - 16 - 220;
        text(list, CRect(M, y + 4, M + 60, y + kLineH), kDim, kNormalFontSmall)->setText("Save in:");
        store_ = path_label(list, CRect(M + 60, y + 2, bx - 8, y + kLineH - 2));
        list->addView(new CTextButton(CRect(bx, y, bx + 90, y + kLineH - 2), this, kChooseStore, "Choose..."));
        list->addView(new CTextButton(CRect(bx + 100, y, bx + 220, y + kLineH - 2), this, kResetStore, "Restore default"));
        y += kLineH;
        text(list, CRect(M, y + 4, W - M - 16, y + 22), kDim, kNormalFontSmall)->setText("More Libraries:");
        y += 22;
        rows_y_ = y;
        for (int i = 0; i < kMaxFolders; i++, y += kLineH) {
            folders_.push_back(path_label(list, CRect(M + 12, y + 2, bx + 90, y + kLineH - 2)));
            removes_.push_back(new CTextButton(CRect(bx + 100, y, bx + 220, y + kLineH - 2), this, kFirstRemove + i,
                                               "Remove"));
            list->addView(removes_.back());
        }
        add_ = new CTextButton(CRect(M + 12, y + 6, M + 132, y + 6 + kLineH - 2), this, kAddFolder, "Add folder...");
        list->addView(add_);
    }

    CMultiLineTextLabel *text(CViewContainer *parent, const CRect &r, const CColor &color, CFontRef font)
    {
        auto *l = new CMultiLineTextLabel(r);
        l->setFontColor(color);
        l->setFont(font);
        l->setHoriAlign(kLeftText);
        l->setTransparency(true);
        l->setLineLayout(CMultiLineTextLabel::LineLayout::wrap);
        parent->addView(l);
        return l;
    }

    void build()
    {
        auto title = makeOwned<CFontDesc>(*kSystemFont);
        title->setSize(16);
        title->setStyle(kBoldFace);
        text(this, CRect(M, 14, W - M - 100, 38), kText, title)->setText("Options");
        addView(new CTextButton(CRect(W - M - 90, 12, W - M, 38), this, kBack_, "Back"));
        text(this, CRect(M, 46, W - M, 80), kDim, kNormalFontSmall)
            ->setText("The plug-in reads these when it starts: a change applies from the next start of the plug-in "
                      "(reload it or restart the DAW). Nothing here is sent to the Virus.");
        // the rows in a scroll view: all of them when they fit, else as many whole rows as fit and a scrollbar
        // (the fixed page cut the seventh option off and put the status line on it, user 2026-11-14)
        const auto &opts = vti::cc::plugin_options();
        const vti::cc::OptionsLayout L = layout();
        const CCoord all = (CCoord)opts.size() * L.row + kLibsH;
        auto *list = new CScrollView(CRect(0, L.rows_top, W, L.rows_top + L.list_h), CRect(0, 0, W - 16, all),
                                     CScrollView::kVerticalScrollbar | CScrollView::kDontDrawFrame |
                                         CScrollView::kAutoHideScrollbars,
                                     12);
        list->setBackgroundColor(kBack);
        if (auto *bar = list->getVerticalScrollbar()) {
            bar->setBackgroundColor(kBack);
            bar->setFrameColor(kBack);
            bar->setScrollerColor(kDim);
        }
        addView(list);
        CCoord y = 0;
        for (size_t i = 0; i < opts.size(); i++, y += L.row) {
            auto *box = new CCheckBox(CRect(M, y, W - M - 16, y + 22), this, kFirstOption + (int)i, opts[i].title);
            box->setFontColor(kText);
            box->setFont(kNormalFont);
            list->addView(box);
            boxes_.push_back(box);
            text(list, CRect(M + 24, y + 22, W - M - 16, y + L.row - 4), kDim, kNormalFontSmall)->setText(opts[i].hint);
        }
        build_libraries(list, y);
        message_ = new CTextLabel(CRect(M, L.message_y, W - M, L.message_y + L.message_h));
        message_->setFontColor(kAccent);
        message_->setFont(kNormalFontSmall);
        message_->setHoriAlign(kLeftText);
        message_->setTransparency(true);
        addView(message_);
    }

    void refresh()
    {
        const auto &opts = vti::cc::plugin_options();
        for (size_t i = 0; i < boxes_.size() && i < opts.size(); i++)
            boxes_[i]->setValue(vti::cc::plugin_option(opts[i].name) ? 1.f : 0.f);
        const std::string store = vti::cc::setting("library-store");
        if (store_)
            store_->setText((store.empty() ? vti::library_dir() + " (Documents)" : store).c_str());
        const auto f = more_folders();
        for (size_t i = 0; i < folders_.size(); i++) {
            folders_[i]->setText(i < f.size() ? f[i].c_str() : (i == 0 && f.empty() ? "(none)" : ""));
            removes_[i]->setVisible(i < f.size());
        }
        if (add_) { // right under the last folder, not under the empty rows
            const CCoord ay = rows_y_ + (CCoord)std::max<size_t>(f.size(), 1) * kLineH + 6;
            add_->setViewSize(CRect(M + 12, ay, M + 132, ay + kLineH - 2));
            add_->setMouseableArea(add_->getViewSize());
            add_->setVisible((int)f.size() < kMaxFolders);
        }
        invalid();
    }
};

} // namespace

CCoord options_page_height() { return layout().height; }

CViewContainer *make_options_page(std::function<void()> back)
{
    auto *p = new OptionsPage(std::move(back));
    p->setVisible(false);
    return p;
}

void set_options_page_active(CViewContainer *page, bool on)
{
    if (auto *p = dynamic_cast<OptionsPage *>(page))
        p->activate(on);
}

} // namespace tirevive
