cmake_minimum_required(VERSION 3.24)
project(XRI VERSION 0.4.5 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
if(MSVC)
    # HDF5 exceptions must unwind RAII handles and QMutexLocker even when an
    # SDK/toolchain cache provides empty CMAKE_CXX_FLAGS.
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/EHsc> $<$<CONFIG:Release>:/O2>)
    # /utf-8 also changes localized /showIncludes diagnostics to UTF-8.
    # Probe with the same flag so Ninja records header dependencies correctly.
    set(dependency_probe "${CMAKE_BINARY_DIR}/CMakeFiles/xri_dependency_probe")
    file(WRITE "${dependency_probe}.h" "// MSVC dependency prefix probe\n")
    file(WRITE "${dependency_probe}.cpp" "#include \"xri_dependency_probe.h\"\n")
    execute_process(COMMAND "${CMAKE_CXX_COMPILER}" /nologo /utf-8 /showIncludes /EP "${dependency_probe}.cpp"
        OUTPUT_VARIABLE probe_output ERROR_VARIABLE probe_errors ENCODING UTF-8)
    set(probe_output "${probe_output}${probe_errors}")
    if(probe_output MATCHES "(^|[\r\n])([^\r\n]*:)[ \t]+[A-Za-z]:")
        set(CMAKE_CL_SHOWINCLUDES_PREFIX "${CMAKE_MATCH_2}")
    endif()
endif()
find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Concurrent)
get_target_property(XRI_QT_MOC Qt6::moc LOCATION)
get_filename_component(XRI_QT_TOOLS_DIR "${XRI_QT_MOC}" DIRECTORY)
find_program(XRI_LRELEASE NAMES lrelease-qt6 lrelease6 lrelease
    HINTS "${XRI_QT_TOOLS_DIR}" "${XRI_QT_TOOLS_DIR}/../bin" REQUIRED)
find_package(HDF5 REQUIRED COMPONENTS C HL)
find_package(TBB REQUIRED COMPONENTS tbb)
set(XRI_FOIL_PRESET_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/calibration/target_kapton_55.calibration.h5"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/calibration/target_kapton_55.roi.json")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/calibration")
foreach(preset_file IN LISTS XRI_FOIL_PRESET_FILES)
    get_filename_component(preset_name "${preset_file}" NAME)
    configure_file("${preset_file}" "calibration/${preset_name}" COPYONLY)
endforeach()
add_library(xri_imaging STATIC src/Imaging.h src/ImagingIO.h src/ImagingIO.cpp src/BondVolume.cpp src/BondVolume.h
    src/BondDirect.cpp src/BondDirect.h src/BondDirectIO.cpp
    src/Absorption.h src/Absorption.cpp src/AnalyzerGeometry.h src/AnalyzerGeometry.cpp
    src/SpectralMask.cpp src/SpectralMask.h src/Spectroscopy.cpp src/Spectroscopy.h
    src/SpectrumProcessing.cpp src/SpectrumProcessing.h
    src/ImagingConfig.cpp src/ImagingPsf.cpp src/ImagingSolver.cpp src/ImagingFit.cpp src/ImagingStability.cpp src/Imaging.cpp src/Isosurface.cpp src/Isosurface.h)
target_include_directories(xri_imaging PUBLIC src third_party/eigen3 ${HDF5_INCLUDE_DIRS})
target_compile_definitions(xri_imaging PUBLIC EIGEN_MPL2_ONLY)
if(WIN32)
    target_compile_definitions(xri_imaging PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
target_link_libraries(xri_imaging PUBLIC Qt6::Widgets ${HDF5_LIBRARIES} ${HDF5_HL_LIBRARIES} TBB::tbb)
if(MSVC)
    target_compile_options(xri_imaging PRIVATE /utf-8 /W4)
endif()
qt_add_executable(XRI WIN32 src/main.cpp src/HdfFile.cpp src/HdfFile.h
    src/ScientificPlot.cpp src/ScientificPlot.h src/MainWindow.cpp src/MainWindow.h
    src/CrystalRoi.cpp src/CrystalRoi.h src/RoiDialog.cpp src/RoiDialog.h)
target_compile_definitions(XRI PRIVATE XRI_VERSION="${PROJECT_VERSION}")
set(XRI_THEME_SOURCES src/UiTheme.cpp src/UiTheme.h src/UiLanguage.cpp src/UiLanguage.h)
set(XRI_THEME_FONTS
    assets/fonts/NotoSans-Regular.ttf assets/fonts/NotoSans-Bold.ttf
    assets/fonts/SourceHanSansCN-Regular.otf assets/fonts/SourceHanSansCN-Bold.otf)
set(XRI_FONT_LICENSES assets/fonts/NotoSans-OFL.txt assets/fonts/SourceHanSans-OFL.txt)
target_sources(XRI PRIVATE ${XRI_THEME_SOURCES})
qt_add_resources(XRI "theme_fonts" BIG_RESOURCES PREFIX "/" FILES ${XRI_THEME_FONTS})
qt_add_resources(XRI "theme_stylesheet" PREFIX "/" FILES assets/xri-theme.qss)
set(XRI_LUCIDE_ICONS
    assets/lucide/chart-line.svg assets/lucide/check.svg assets/lucide/chevron-down.svg
    assets/lucide/chevron-left.svg assets/lucide/chevron-right.svg assets/lucide/crosshair.svg
    assets/lucide/download.svg assets/lucide/filter.svg assets/lucide/folder-open.svg
    assets/lucide/image.svg assets/lucide/layers.svg assets/lucide/pause.svg assets/lucide/play.svg
    assets/lucide/plus.svg assets/lucide/rotate-ccw.svg assets/lucide/save.svg assets/lucide/scan.svg
    assets/lucide/sliders-horizontal.svg assets/lucide/square.svg)
qt_add_resources(XRI "app_icons" PREFIX "/" FILES assets/xri.png ${XRI_LUCIDE_ICONS})
set(XRI_TRANSLATIONS)
foreach(catalog xri_en xri_qt_zh_CN)
    set(translation_source "${CMAKE_CURRENT_SOURCE_DIR}/translations/${catalog}.ts")
    set(translation_binary "${CMAKE_CURRENT_BINARY_DIR}/${catalog}.qm")
    add_custom_command(OUTPUT "${translation_binary}"
        COMMAND "${XRI_LRELEASE}" "${translation_source}" -qm "${translation_binary}"
        DEPENDS "${translation_source}" VERBATIM)
    list(APPEND XRI_TRANSLATIONS "${translation_binary}")
endforeach()
qt_add_resources(XRI "ui_translations" PREFIX "/i18n" BASE "${CMAKE_CURRENT_BINARY_DIR}"
    FILES ${XRI_TRANSLATIONS})
set(WORKSPACE_PATH_SOURCES src/WorkspacePaths.cpp src/WorkspacePaths.h)
target_sources(XRI PRIVATE ${WORKSPACE_PATH_SOURCES})
set(ROI_DETECTION_SOURCES src/RoiDetectionDialog.cpp src/RoiDetectionDialog.h)
target_sources(XRI PRIVATE ${ROI_DETECTION_SOURCES})
qt_add_resources(XRI "roi_detection" PREFIX "/" FILES scripts/roi_maskrcnn.py)
if(WIN32)
    target_sources(XRI PRIVATE assets/xri.rc)
    target_include_directories(XRI PRIVATE "$<$<COMPILE_LANGUAGE:RC>:${CMAKE_CURRENT_SOURCE_DIR}/assets>")
    set_property(SOURCE assets/xri.rc APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/xri.ico")
endif()
set(SPECTRUM_CORE_SOURCES src/ComptonProcessing.cpp src/ComptonProcessing.h)
set(SPECTROSCOPY_SOURCES ${SPECTRUM_CORE_SOURCES} src/SpectralMaskDialog.cpp src/SpectralMaskDialog.h
    src/SpectrumPlot.cpp src/SpectrumPlot.h src/SpectroscopyDialog.cpp src/SpectroscopyDialog.h
    src/SpectrumProcessingPage.cpp src/SpectrumProcessingPage.h)
target_sources(XRI PRIVATE ${SPECTROSCOPY_SOURCES})
set(XRI_DABAX_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/dabax")
set(XRI_DABAX_FILES "${XRI_DABAX_DIR}/ComptonProfiles.dat" "${XRI_DABAX_DIR}/ComptonShellMap.tsv")
qt_add_resources(XRI "dabax_profiles" PREFIX "/dabax" BASE "${XRI_DABAX_DIR}"
    FILES ${XRI_DABAX_FILES})
set(BOND_WIDGET_SOURCES src/BondWorkspace.cpp src/BondWorkspace.h src/BondFigures.cpp src/BondFigures.h
    src/ImagingInputUi.h)
target_sources(XRI PRIVATE ${BOND_WIDGET_SOURCES})
set(IMAGING_UI_SOURCES src/ImagingDialog.cpp src/ImagingDialog.h src/AnimatedGif.cpp src/AnimatedGif.h)
target_sources(XRI PRIVATE ${IMAGING_UI_SOURCES})
target_include_directories(XRI PRIVATE ${HDF5_INCLUDE_DIRS})
target_link_libraries(XRI PRIVATE Qt6::Widgets Qt6::Concurrent ${HDF5_LIBRARIES} xri_imaging)
if(MSVC)
    target_compile_options(XRI PRIVATE /W4 /utf-8 /permissive-)
    target_compile_definitions(XRI PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    set(xri_test_scan "${CMAKE_SOURCE_DIR}/workspace/Data/15469_grid_scan_20261014231918_1.nxs")
    if(NOT EXISTS "${xri_test_scan}")
        set(xri_test_scan "${CMAKE_SOURCE_DIR}/workspace/Data/3D/15469_grid_scan_20261014231918_1.nxs")
    endif()
    if(NOT EXISTS "${xri_test_scan}")
        set(xri_test_scan "${CMAKE_SOURCE_DIR}/Data/15469_grid_scan_20261014231918_1.nxs")
    endif()
    qt_add_executable(xri_tests tests/HdfTests.cpp src/HdfFile.cpp src/HdfFile.h)
    target_sources(xri_tests PRIVATE src/CrystalRoi.cpp src/CrystalRoi.h)
    target_include_directories(xri_tests PRIVATE src ${HDF5_INCLUDE_DIRS})
    target_link_libraries(xri_tests PRIVATE Qt6::Core ${HDF5_LIBRARIES})
    if(MSVC)
        target_compile_options(xri_tests PRIVATE /utf-8)
    endif()
    add_test(NAME hdf_regression COMMAND xri_tests "${xri_test_scan}")
    qt_add_executable(xri_gui_tests tests/GuiTests.cpp src/MainWindow.cpp src/MainWindow.h
        src/ScientificPlot.cpp src/ScientificPlot.h src/HdfFile.cpp src/HdfFile.h
        src/CrystalRoi.cpp src/CrystalRoi.h src/RoiDialog.cpp src/RoiDialog.h)
    qt_add_resources(xri_gui_tests "lucide_icons" PREFIX "/" FILES ${XRI_LUCIDE_ICONS})
    target_sources(xri_gui_tests PRIVATE ${XRI_THEME_SOURCES})
    qt_add_resources(xri_gui_tests "test_theme_fonts" BIG_RESOURCES PREFIX "/" FILES ${XRI_THEME_FONTS})
    qt_add_resources(xri_gui_tests "theme_stylesheet" PREFIX "/" FILES assets/xri-theme.qss)
    qt_add_resources(xri_gui_tests "ui_translations" PREFIX "/i18n" BASE "${CMAKE_CURRENT_BINARY_DIR}"
        FILES ${XRI_TRANSLATIONS})
    qt_add_resources(xri_gui_tests "dabax_profiles" PREFIX "/dabax" BASE "${XRI_DABAX_DIR}"
        FILES ${XRI_DABAX_FILES})
    target_sources(xri_gui_tests PRIVATE ${ROI_DETECTION_SOURCES} ${WORKSPACE_PATH_SOURCES})
    qt_add_resources(xri_gui_tests "roi_detection" PREFIX "/" FILES scripts/roi_maskrcnn.py)
    set_target_properties(xri_gui_tests PROPERTIES WIN32_EXECUTABLE FALSE)
    target_sources(xri_gui_tests PRIVATE ${SPECTROSCOPY_SOURCES} ${BOND_WIDGET_SOURCES})
    target_sources(xri_gui_tests PRIVATE ${IMAGING_UI_SOURCES})
    target_include_directories(xri_gui_tests PRIVATE src ${HDF5_INCLUDE_DIRS})
    target_link_libraries(xri_gui_tests PRIVATE Qt6::Widgets Qt6::Concurrent Qt6::Test ${HDF5_LIBRARIES} xri_imaging)
    if(MSVC)
        target_compile_options(xri_gui_tests PRIVATE /utf-8)
        target_compile_definitions(xri_gui_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    endif()
    add_test(NAME gui_regression COMMAND xri_gui_tests)
    set_tests_properties(gui_regression PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;XRI_TEST_FILE=${xri_test_scan}")
    qt_add_executable(xri_spectroscopy_tests tests/SpectroscopyTests.cpp tests/SpectrumFixture.h
        ${SPECTRUM_CORE_SOURCES} src/CrystalRoi.cpp src/CrystalRoi.h src/HdfFile.cpp src/HdfFile.h)
    qt_add_resources(xri_spectroscopy_tests "dabax_profiles" PREFIX "/dabax" BASE "${XRI_DABAX_DIR}"
        FILES ${XRI_DABAX_FILES})
    set_target_properties(xri_spectroscopy_tests PROPERTIES WIN32_EXECUTABLE FALSE)
    target_include_directories(xri_spectroscopy_tests PRIVATE src ${HDF5_INCLUDE_DIRS})
    target_link_libraries(xri_spectroscopy_tests PRIVATE Qt6::Core ${HDF5_LIBRARIES} xri_imaging)
    if(MSVC)
        target_compile_options(xri_spectroscopy_tests PRIVATE /utf-8)
        target_compile_definitions(xri_spectroscopy_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    endif()
    add_test(NAME spectroscopy_regression COMMAND xri_spectroscopy_tests)
    qt_add_executable(xri_imaging_tests tests/ImagingTests.cpp tests/ImagingFixture.h
        src/HdfFile.cpp src/HdfFile.h src/CrystalRoi.cpp src/CrystalRoi.h)
    set_target_properties(xri_imaging_tests PROPERTIES WIN32_EXECUTABLE FALSE)
    target_link_libraries(xri_imaging_tests PRIVATE xri_imaging)
    if(MSVC)
        target_compile_options(xri_imaging_tests PRIVATE /utf-8)
    endif()
    add_test(NAME imaging_regression COMMAND xri_imaging_tests)
    set_tests_properties(imaging_regression PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 120)
    set_tests_properties(hdf_regression gui_regression spectroscopy_regression PROPERTIES TIMEOUT 120)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    include(GNUInstallDirs)
    install(TARGETS XRI RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES ${XRI_FOIL_PRESET_FILES} DESTINATION ${CMAKE_INSTALL_DATADIR}/xri-tools/calibration)
    install(FILES assets/io.github.HCarrots.XRItools.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES assets/xri.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/96x96/apps
        RENAME io.github.HCarrots.XRItools.png)
    install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/xri-tools RENAME copyright)
    install(FILES README.md THIRD_PARTY.md DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/xri-tools)
    install(FILES docs/absorption-and-concentration.md docs/direct-tomography-mode.md
        DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/xri-tools/docs)
    install(FILES assets/lucide/LICENSE assets/lucide/LICENSE.feather
        DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/xri-tools/lucide)
    install(FILES ${XRI_FONT_LICENSES} DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/xri-tools/fonts)
    install(FILES "${XRI_DABAX_DIR}/LICENSE" "${XRI_DABAX_DIR}/xraylib-LICENSE"
        DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/xri-tools/dabax)
    set(XRI_ROI_MODEL "" CACHE FILEPATH "Optional trained Mask R-CNN weights for automatic ROI detection")
    if(XRI_ROI_MODEL)
        install(FILES "${XRI_ROI_MODEL}" DESTINATION ${CMAKE_INSTALL_DATADIR}/xri-tools/models
            RENAME roi-maskrcnn.pt)
    endif()
    set(XRI_BUNDLED_HDF5_LICENSE "" CACHE FILEPATH "License file for an HDF5 library linked into the Linux package")
    if(XRI_BUNDLED_HDF5_LICENSE)
        install(FILES "${XRI_BUNDLED_HDF5_LICENSE}"
            DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/xri-tools RENAME HDF5-COPYING)
    endif()

    set(CPACK_GENERATOR DEB)
    set(CPACK_PACKAGE_NAME xri-tools)
    set(CPACK_PACKAGE_CONTACT "HCarrots")
    set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/HCarrots/XRItools")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Synchrotron HDF5 and NeXus viewer, spectroscopy and 3D imaging")
    set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    set(CPACK_DEBIAN_PACKAGE_SECTION science)
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "qt6-qpa-plugins, qt6-svg-plugins | libqt6svg6 (<< 6.10)")
    set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "qt6-wayland, fonts-noto-cjk, qt6-translations-l10n")
    include(CPack)
else()
    install(TARGETS XRI RUNTIME DESTINATION .)
    install(FILES docs/absorption-and-concentration.md docs/direct-tomography-mode.md DESTINATION docs)
    install(FILES ${XRI_FOIL_PRESET_FILES} DESTINATION calibration)
    install(FILES assets/lucide/LICENSE assets/lucide/LICENSE.feather DESTINATION licenses/lucide)
    install(FILES ${XRI_FONT_LICENSES} DESTINATION licenses/fonts)
    install(FILES "${XRI_DABAX_DIR}/LICENSE" "${XRI_DABAX_DIR}/xraylib-LICENSE" DESTINATION licenses/dabax)
endif()
