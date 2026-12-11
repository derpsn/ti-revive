// viruseditor.h - the plug-in editor: the original layout (editor.xml + PNGs from the user's Access installation)
// drawn by the shared EditorRenderer into a VSTGUI view; knobs/sliders by vertical drag, radio buttons and buttons by
// click. Menus, text edits and the custom displays follow (R4).
#pragma once
#include "editor/editorrender.h"
#include "editor/editorsize.h"
#include "pluginterfaces/gui/iplugviewcontentscalesupport.h"
#include "public.sdk/source/vst/vstguieditor.h"
#include "vstgui/lib/cview.h"
#include <chrono>
#include <map>
#include <memory>

namespace vti {

class VirusPlugin;

// Size: the original layout (907 x 513) times the display scale the host reports (Windows/Linux: e.g. 1.5 at
// 150 %; macOS: 1, it scales itself) times the user's zoom: the window can be resized by its handle (100..300 %,
// proportions kept, editorsize.h); the zoom is kept per user for the next editor.
class VirusEditor : public Steinberg::Vst::VSTGUIEditor, public Steinberg::IPlugViewContentScaleSupport {
public:
    explicit VirusEditor(VirusPlugin *plugin);
    ~VirusEditor() override;
    bool PLUGIN_API open(void *parent, const VSTGUI::PlatformType &platformType) override;
    void PLUGIN_API close() override;
    Steinberg::tresult PLUGIN_API removed() override;

    // IPlugViewContentScaleSupport: the host's display scale
    Steinberg::tresult PLUGIN_API setContentScaleFactor(ScaleFactor factor) override;
    // free resizing by the host window's handle, with the layout's proportions
    Steinberg::tresult PLUGIN_API canResize() override { return Steinberg::kResultTrue; }
    Steinberg::tresult PLUGIN_API checkSizeConstraint(Steinberg::ViewRect *rect) override;
    // Wayland (Linux) only with the option "wayland" (and not when a plug frame is set and no IWaylandHost is
    // offered); otherwise no, and a Wayland host (Bitwig 6.2) embeds the editor through X11 (XWayland) as before (#73:
    // the SDK's unconditional yes left Bitwig without a window, E652)
    Steinberg::tresult PLUGIN_API isPlatformTypeSupported(Steinberg::FIDString type) override;
    // Linux: the context the host gave the plug-in factory (entry.cpp), not referenced: the host keeps it while the
    // module is loaded, and a release at process exit could reach a host object already gone
    static Steinberg::FUnknown *factory_context;
    Steinberg::tresult PLUGIN_API onSize(Steinberg::ViewRect *newSize) override;
    bool beforeSizeChange(const VSTGUI::CRect &newSize, const VSTGUI::CRect &oldSize) override;

    double user_zoom() const { return user_zoom_; }
    void reset_zoom(); // back to 100 % (the right-click menu): asks the host; a refusal keeps the size
    bool resize_settling() const; // a host resize within the last 300 ms: the user is still dragging
    // Wayland: full repaints left in the first second (the view's timer); a first draw before the compositor has
    // set up the subsurface never reaches the screen, and later draws send only their own area
    int wayland_repaints = 0;
    // the skin changed (CONFIG page): a new view for the plug-in's current layout (called by the old view's timers)
    void rebuild_view();
    double content_scale() const { return content_scale_; } // the host's display scale

    DELEGATE_REFCOUNT(Steinberg::Vst::VSTGUIEditor)
    Steinberg::tresult PLUGIN_API queryInterface(const Steinberg::TUID iid, void **obj) override;

private:
    VirusPlugin *plugin_;
    double user_zoom_ = 1.0, content_scale_ = 1.0;
    bool resizing_ = false; // inside our own resize request
    double saved_zoom_ = 1.0; // what the ui-zoom file holds
    std::chrono::steady_clock::time_point last_resize_{};
    void save_zoom();
    EditorFit fit(const Steinberg::ViewRect &r) const;
    double zoom() const { return user_zoom_ * content_scale_; }
    void apply_zoom();
};

} // namespace vti
