// optionspage.cpp - see optionspage.h.
#include "optionspage.h"
#include "cc/diag.h"
#include "cc/optionslayout.h"
#include "cc/updatecheck.h"
#include "vstgui/lib/controls/cbuttons.h"
#include "vstgui/lib/controls/ctextlabel.h"
#include "vstgui/lib/controls/icontrollistener.h"
#include "vstgui/lib/controls/cscrollbar.h"
#include "vstgui/lib/cscrollview.h"
#include <string>
#include <vector>

using namespace VSTGUI;

namespace tirevive {
namespace {

const CColor kBack(43, 43, 43), kText(230, 230, 230), kDim(160, 160, 160), kAccent(240, 170, 60);
constexpr CCoord W = kOptionsWidth, M = 20;

vti::cc::OptionsLayout layout()
{
    return vti::cc::options_layout((int)vti::cc::plugin_options().size(), (int)kOptionsMaxHeight);
}
enum Tag { kBack_ = 1, kFirstOption = 100 };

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
        const CCoord all = (CCoord)opts.size() * L.row;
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
