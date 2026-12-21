# class ids (plugin/source/virusplugin.cpp): this platform's id replaces the others in DAW projects (VST3
# moduleinfo "Compatibility", hosts with VST 3.7.5+ support): the original Access plug-in, the TI Revive wrapper
# (Windows/Linux), the TI Revive bridge (macOS) and the test builds' own id
set(VTI_CID_ORIGINAL D9909FB45F730543AC5397BE8958CD31) # as a FUID (E221; the raw bytes read B49F90D9 735F4305..)
set(VTI_CID_WRAPPER B49F90D9735F4305AC5397BE8958CD6B)
set(VTI_CID_BRIDGE 7A1E5C3B4D2F4E619B0C8A172F64D5E9)
set(VTI_CID_TESTS B49F90D9735F4305AC5397BE8958CD94)
if(APPLE)
    set(VTI_CID_NEW ${VTI_CID_BRIDGE})
    set(VTI_CID_OLD ${VTI_CID_ORIGINAL} ${VTI_CID_WRAPPER} ${VTI_CID_TESTS})
else()
    set(VTI_CID_NEW ${VTI_CID_WRAPPER})
    set(VTI_CID_OLD ${VTI_CID_ORIGINAL} ${VTI_CID_BRIDGE} ${VTI_CID_TESTS})
endif()
list(JOIN VTI_CID_OLD "\", \"" VTI_CID_OLD_JSON)
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/compatibility.json "[{\"New\": \"${VTI_CID_NEW}\", \"Old\": [\"${VTI_CID_OLD_JSON}\"]}]\n")
file(RELATIVE_PATH VTI_COMPAT_JSON ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR}/compatibility.json) # the SDK wants it relative

# bundle "TI Revive.vst3" (the product name, "TI Revive Virus Control.vst3" until 0.8.42: the installers remove that
# one; the build target stays VirusTINative)
smtg_add_vst3plugin(VirusTINative PACKAGE_NAME "TI Revive"
    MODULEINFO_COMPATIBILITY ${VTI_COMPAT_JSON} SOURCES_LIST
    source/entry.cpp
    source/virusplugin.cpp
    source/viruseditor.cpp
    source/modernvector.cpp
    ${vst3sdk_SOURCE_DIR}/public.sdk/source/vst/vstguieditor.cpp
    ${vst3sdk_SOURCE_DIR}/public.sdk/source/vst/vstsinglecomponenteffect.cpp
)
target_link_libraries(VirusTINative PRIVATE sdk vstgui_support vticore)
# the CC chart of "Panel as MIDI controller" (#70) for the "?" menu, in Contents/Resources on every platform, so every
# package that carries the bundle carries it (the Windows MSI lists it: native/packaging/windows/native.wxs); made from
# docs/controller-cc.md by scripts/chart-pdf.py
if(MSVC)
    # the SDK's resource step breaks on the space in "TI Revive.vst3" under MSBuild (CI 47881351339): copy it ourselves,
    # next to the binary's Contents/x86_64-win folder
    add_custom_command(TARGET VirusTINative POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:VirusTINative>/../Resources"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/../docs/controller-cc.pdf"
                "$<TARGET_FILE_DIR:VirusTINative>/../Resources/controller-cc.pdf")
else()
    smtg_target_add_plugin_resource(VirusTINative ../docs/controller-cc.pdf)
endif()
# the Modern skin's typeface (IBM Plex Sans, and IBM Plex Mono for the browser's lists; SIL Open Font License, the
# same licence text for both) in Contents/Resources/Fonts, the folder VSTGUI
# adds to the system's fonts on every platform; its licence beside the folder, not in it (the Windows loader hands
# every file there to DirectWrite as a font). The Windows MSI lists the files (native/packaging/windows/native.wxs).
set(VTI_FONTS IBMPlexSans-Regular.ttf IBMPlexSans-Bold.ttf IBMPlexMono-Regular.ttf)
if(MSVC) # copied by hand for the same reason as the chart
    add_custom_command(TARGET VirusTINative POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:VirusTINative>/../Resources/Fonts"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_CURRENT_SOURCE_DIR}/../resources/fonts/IBM-Plex-Sans-LICENSE.txt"
                "$<TARGET_FILE_DIR:VirusTINative>/../Resources/IBM-Plex-Sans-LICENSE.txt")
    foreach(_f ${VTI_FONTS})
        add_custom_command(TARGET VirusTINative POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/../resources/fonts/${_f}"
                    "$<TARGET_FILE_DIR:VirusTINative>/../Resources/Fonts/${_f}")
    endforeach()
else()
    smtg_target_add_plugin_resource(VirusTINative ../resources/fonts/IBM-Plex-Sans-LICENSE.txt)
    foreach(_f ${VTI_FONTS})
        smtg_target_add_plugin_resource(VirusTINative ../resources/fonts/${_f} Fonts)
    endforeach()
endif()
# the commit in diag.log, so test builds of one version can be told apart (#50, E563)
# shortcut: read at configure time only; a local build reconfigured later keeps the old commit (CI configures fresh)
execute_process(COMMAND git rev-parse --short=8 HEAD WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                OUTPUT_VARIABLE VTI_GIT_REV OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT VTI_GIT_REV)
    set(VTI_GIT_REV "unknown")
endif()
target_compile_definitions(VirusTINative PRIVATE VTI_GIT_REV="${VTI_GIT_REV}")
# the popup menus' own top-level windows (source/popupwindow.h)
if(WIN32)
    target_sources(VirusTINative PRIVATE source/popupwindow_win.cpp)
elseif(APPLE)
    target_sources(VirusTINative PRIVATE source/popupwindow_mac.mm)
    set_source_files_properties(source/popupwindow_mac.mm PROPERTIES COMPILE_FLAGS -fobjc-arc)
    target_link_libraries(VirusTINative PRIVATE "-framework Cocoa")
else()
    target_sources(VirusTINative PRIVATE source/popupwindow_x11.cpp)
    # the monitors for the menus' work area (workarea.h) where the window manager has no per-monitor work areas
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(XCB_RANDR REQUIRED IMPORTED_TARGET xcb-randr)
    target_link_libraries(VirusTINative PRIVATE PkgConfig::XCB_RANDR)
    if(SMTG_ENABLE_WAYLAND_SUPPORT)
        target_compile_definitions(VirusTINative PRIVATE VTI_WAYLAND=1)
    endif()
endif()
target_compile_definitions(VirusTINative PRIVATE VTI_NATIVE_VERSION="${PROJECT_VERSION}" TIREVIVE_RELEASE="${TIREVIVE_RELEASE}")
if(MSVC) # crash analysis: debug info + a linker map (function RVAs) next to the build, uploaded by CI
    target_compile_options(VirusTINative PRIVATE /Zi)
    target_link_options(VirusTINative PRIVATE /DEBUG /OPT:REF /OPT:ICF /MAP:$<TARGET_FILE_DIR:VirusTINative>/VirusTINative.map)
endif()
