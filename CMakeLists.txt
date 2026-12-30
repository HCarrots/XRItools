cmake_minimum_required(VERSION 3.24)
project(XRI VERSION 0.8.5 LANGUAGES C CXX)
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
find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Concurrent Svg Pdf)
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
add_library(xri_artifact_catalog STATIC src/save/ArtifactCatalog.cpp src/save/ArtifactCatalog.h
    src/save/ArtifactCatalogQt.h src/save/ConfigType.h)
target_include_directories(xri_artifact_catalog PUBLIC src)
target_link_libraries(xri_artifact_catalog PUBLIC Qt6::Core)
if(MSVC)
    target_compile_options(xri_artifact_catalog PRIVATE /utf-8 /W4)
endif()
add_executable(xri_artifacts tools/xri_artifacts.cpp)
target_link_libraries(xri_artifacts PRIVATE xri_artifact_catalog)
if(MSVC)
    target_compile_options(xri_artifacts PRIVATE /utf-8)
endif()
add_library(xri_smoothing STATIC src/SpectrumSmoothing.cpp src/SpectrumSmoothing.h src/PolynomialBasis.h)
target_include_directories(xri_smoothing PUBLIC src PRIVATE third_party/eigen3)
target_link_libraries(xri_smoothing PUBLIC Qt6::Core)
target_compile_definitions(xri_smoothing PRIVATE EIGEN_MPL2_ONLY)
if(MSVC)
    target_compile_options(xri_smoothing PRIVATE /utf-8 /W4)
    target_compile_definitions(xri_smoothing PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

add_library(xri_imaging STATIC src/Save.cpp src/Save.h src/Imaging.h src/ImagingIO.h src/ImagingIO.cpp src/BondVolume.cpp src/BondVolume.h
    src/BondDirect.cpp src/BondDirect.h src/BondDirectIO.cpp
    src/Absorption.h src/Absorption.cpp src/AnalyzerGeometry.h src/AnalyzerGeometry.cpp
    src/SpectralMask.cpp src/SpectralMask.h src/Spectroscopy.cpp src/Spectroscopy.h
    src/ScanEnergy.cpp src/ScanEnergy.h
    src/AirBackground.cpp src/AirBackground.h
    src/SpectrumProcessing.cpp src/SpectrumProcessing.h
    src/qmerge/QMerge.h src/qmerge/QMerge.cpp src/qmerge/QMergeInput.cpp src/qmerge/QMergeOutput.cpp
    src/ImagingConfig.cpp src/ImagingPsf.cpp src/ImagingSolver.cpp src/ImagingFit.cpp src/ImagingStability.cpp src/Imaging.cpp src/Isosurface.cpp src/Isosurface.h)
target_include_directories(xri_imaging PUBLIC src third_party/eigen3 ${HDF5_INCLUDE_DIRS})
target_compile_definitions(xri_imaging PUBLIC EIGEN_MPL2_ONLY)
if(WIN32)
    target_compile_definitions(xri_imaging PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
target_link_libraries(xri_imaging PUBLIC xri_artifact_catalog xri_smoothing Qt6::Widgets ${HDF5_LIBRARIES} ${HDF5_HL_LIBRARIES} TBB::tbb)
if(MSVC)
    target_compile_options(xri_imaging PRIVATE /utf-8 /W4)
endif()
qt_add_executable(XRI WIN32 src/main.cpp src/HdfFile.cpp src/HdfFile.h
    src/ScientificPlot.cpp src/ScientificPlot.h src/MainWindow.cpp src/MainWindow.h
    src/WorkflowUi.cpp src/WorkflowUi.h
    src/CrystalRoi.cpp src/CrystalRoi.h src/RoiDialog.cpp src/RoiDialog.h)
target_compile_definitions(XRI PRIVATE XRI_VERSION="${PROJECT_VERSION}")
set(XRI_THEME_SOURCES src/UiTheme.cpp src/UiTheme.h src/UiLanguage.cpp src/UiLanguage.h)
set(XRI_THEME_FONTS
    assets/fonts/NotoSans-Regular.ttf assets/fonts/NotoSans-Bold.ttf
    assets/fonts/SourceHanSansCN-Regular.otf assets/fonts/SourceHanSansCN-Bold.otf)
set(XRI_FONT_LICENSES assets/fonts/NotoSans-OFL.txt assets/fonts/SourceHanSans-OFL.txt)
add_library(xri_air_core STATIC src/AirImage.cpp src/AirImage.h src/AirFrame.cpp src/AirFrame.h
    src/AirLearning.cpp src/AirLearning.h src/AirMotion.cpp)
target_include_directories(xri_air_core PUBLIC src PRIVATE third_party/eigen3)
target_compile_definitions(xri_air_core PRIVATE EIGEN_MPL2_ONLY)
if(MSVC)
    target_compile_options(xri_air_core PRIVATE /utf-8 /fp:precise)
endif()
set(AIR_IMAGE_SOURCES
    src/AirImageData.cpp src/AirImageData.h src/AirImageView.cpp src/AirImageView.h
    src/AirImageWorkspace.cpp src/AirImageWorkspace.h)
target_sources(XRI PRIVATE ${XRI_THEME_SOURCES} ${AIR_IMAGE_SOURCES})
qt_add_resources(XRI "theme_fonts" BIG_RESOURCES PREFIX "/" FILES ${XRI_THEME_FONTS})
qt_add_resources(XRI "theme_stylesheet" PREFIX "/" FILES assets/xri-theme.qss)
set(XRI_LUCIDE_ICONS
    assets/lucide/chart-line.svg assets/lucide/check.svg assets/lucide/chevron-down.svg
    assets/lucide/chevron-left.svg assets/lucide/chevron-right.svg assets/lucide/crosshair.svg
    assets/lucide/download.svg assets/lucide/filter.svg assets/lucide/folder-open.svg
    assets/lucide/image.svg assets/lucide/layers.svg assets/lucide/pause.svg assets/lucide/play.svg
    assets/lucide/plus.svg assets/lucide/rotate-ccw.svg assets/lucide/save.svg assets/lucide/scan.svg
    assets/lucide/sliders-horizontal.svg assets/lucide/square.svg assets/lucide/circle-alert.svg)
qt_add_resources(XRI "app_icons" PREFIX "/" FILES assets/xri.png assets/compare-spectra.svg assets/predict-spectrum.svg assets/air-scattering.svg assets/q-merge.svg ${XRI_LUCIDE_ICONS})
foreach(catalog xri_en xri_qt_zh_CN)
    set(translation_source "${CMAKE_CURRENT_SOURCE_DIR}/translations/${catalog}.ts")
    set(translation_binary "${CMAKE_CURRENT_BINARY_DIR}/${catalog}.qm")
    add_custom_command(OUTPUT "${translation_binary}"
        COMMAND "${XRI_LRELEASE}" "${translation_source}" -qm "${translation_binary}"
        DEPENDS "${translation_source}" VERBATIM)
    set(${catalog}_QM "${translation_binary}")
endforeach()
set(XRI_TRANSLATIONS "${xri_en_QM}" "${xri_qt_zh_CN_QM}")
qt_add_resources(XRI "ui_translations" PREFIX "/i18n" BASE "${CMAKE_CURRENT_BINARY_DIR}"
    FILES ${XRI_TRANSLATIONS})
set(WORKSPACE_PATH_SOURCES src/WorkspacePaths.cpp src/WorkspacePaths.h
    src/AnalysisPage.cpp src/AnalysisPage.h
    src/SampleStore.cpp src/SampleStore.h src/MainWindowSamples.cpp src/ProjectOverview.cpp src/BrowserFrames.cpp
    src/SpectroscopySession.cpp src/SpectroscopySession.h
    src/ProjectArchive.cpp src/ProjectArchive.h src/AnalysisSession.cpp
    src/SampleBrowser.cpp src/SampleBrowser.h src/SampleCatalog.cpp src/SampleCatalog.h)
target_sources(XRI PRIVATE ${WORKSPACE_PATH_SOURCES})
set(ROI_DETECTION_SOURCES src/RoiDetectionDialog.cpp src/RoiDetectionDialog.h
    src/RoiReference.cpp src/RoiReference.h
    src/RoiReferenceDialog.cpp src/RoiReferenceDialog.h src/SpotMaskView.h
    src/SpotRoiPlan.cpp src/SpotRoiPlan.h)
target_sources(XRI PRIVATE ${ROI_DETECTION_SOURCES})
qt_add_resources(XRI "roi_reference" PREFIX "/" FILES assets/roi/ROI_20261228.json)
option(XRI_ROI_NATIVE "Build the native CPU Mask R-CNN worker" ${WIN32})
if(XRI_ROI_NATIVE)
    include(src/roi/NativeRoi.cmake)
    target_compile_definitions(XRISpot PRIVATE XRI_VERSION="${PROJECT_VERSION}")
    target_compile_definitions(XRI PRIVATE XRI_ROI_NATIVE)
endif()
if(WIN32)
    target_sources(XRI PRIVATE assets/xri.rc)
    target_include_directories(XRI PRIVATE "$<$<COMPILE_LANGUAGE:RC>:${CMAKE_CURRENT_SOURCE_DIR}/assets>")
    set_property(SOURCE assets/xri.rc APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/xri.ico")
endif()
set(SPECTRUM_CORE_SOURCES src/ComptonProcessing.cpp src/ComptonProcessing.h)
set(PREDICTION_CORE_SOURCES src/prediction/DabaxPrediction.cpp src/prediction/DabaxPrediction.h
    src/prediction/SpectrumPrediction.cpp src/prediction/SpectrumPrediction.h)
set(SPECTROSCOPY_SOURCES ${SPECTRUM_CORE_SOURCES} src/SpectralMaskDialog.cpp src/SpectralMaskDialog.h
    src/qmerge/QMergePage.h src/qmerge/QMergePage.cpp src/qmerge/QMergeWorkspace.cpp
    src/qmerge/QMergeView.h src/qmerge/QMergeView.cpp
    ${PREDICTION_CORE_SOURCES} src/prediction/PredictionPage.cpp src/prediction/PredictionPage.h
    src/AirBackgroundPanel.cpp src/AirBackgroundPanel.h
    src/SpectrumPlot.cpp src/SpectrumPlot.h src/SpectrumPresentation.cpp src/SpectrumStyle.h src/SpectrumFigure.cpp
    src/SpectroscopyDialog.cpp src/SpectroscopyDialog.h
    src/SpectrumProcessingPage.cpp src/SpectrumExtractionPage.cpp src/SpectrumProcessingPage.h)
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
target_link_libraries(XRI PRIVATE Qt6::Widgets Qt6::Concurrent ${HDF5_LIBRARIES} xri_imaging xri_air_core)
if(MSVC)
    target_compile_options(XRI PRIVATE /W4 /utf-8 /permissive-)
    target_compile_definitions(XRI PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
set(COMPARE_CORE_SOURCES src/compare/SpectrumFile.cpp src/compare/SpectrumImport.cpp src/compare/Normalization.cpp src/compare/CompareProject.cpp)
set(COMPARE_SOURCES ${COMPARE_CORE_SOURCES} src/compare/RootStyle.cpp src/compare/RootCanvas.cpp
    src/compare/ProjectWindow.cpp src/compare/ProjectWindowUi.cpp src/compare/ProjectWindowImport.cpp
    src/compare/ProjectWindowExport.cpp src/compare/Export.cpp)
# The workbench and comparison tests share the editor and numerical implementation.
add_library(xri_compare STATIC ${COMPARE_SOURCES})
target_include_directories(xri_compare PUBLIC src)
target_link_libraries(xri_compare PUBLIC xri_smoothing Qt6::Widgets Qt6::Concurrent Qt6::Svg Qt6::Pdf)
if(MSVC)
    target_compile_options(xri_compare PRIVATE /W4 /utf-8 /fp:strict)
    target_compile_definitions(xri_compare PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(xri_compare PRIVATE -ffp-contract=off)
endif()
target_link_libraries(XRI PRIVATE xri_compare)
if(WIN32)
    foreach(xri_program IN ITEMS XRI XRISpot)
        if(TARGET ${xri_program})
            configure_file(assets/version.rc.in "${CMAKE_CURRENT_BINARY_DIR}/${xri_program}-version.rc" @ONLY)
            target_sources(${xri_program} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/${xri_program}-version.rc")
        endif()
    endforeach()
endif()
include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(xri_air_image_tests tests/AirImageTests.cpp)
    target_link_libraries(xri_air_image_tests PRIVATE Qt6::Test xri_air_core)
    set_target_properties(xri_air_image_tests PROPERTIES WIN32_EXECUTABLE FALSE)
    if(MSVC)
        target_compile_options(xri_air_image_tests PRIVATE /utf-8 /fp:precise)
    endif()
    add_test(NAME air_image_regression COMMAND xri_air_image_tests)
    if(XRI_ROI_NATIVE)
        qt_add_executable(xri_spot_tests tests/SpotDetectionTests.cpp src/roi/SpotDetection.cpp
            src/roi/SpotWeights.cpp src/HdfFile.cpp)
        target_link_libraries(xri_spot_tests PRIVATE Qt6::Test xri_imaging)
        set_target_properties(xri_spot_tests PROPERTIES WIN32_EXECUTABLE FALSE)
        if(MSVC)
            target_compile_options(xri_spot_tests PRIVATE /utf-8 /fp:precise)
        elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(xri_spot_tests PRIVATE -ffp-contract=off)
        endif()
        if(XRI_ROI_WEIGHTS STREQUAL "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/roi-maskrcnn.safetensors")
            target_compile_definitions(xri_spot_tests PRIVATE XRI_REFERENCE_MODEL)
        endif()
        add_dependencies(xri_spot_tests XRISpot)
        add_test(NAME spot_detection_regression COMMAND xri_spot_tests)
        set_tests_properties(spot_detection_regression PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 120)
    endif()
    qt_add_executable(xri_compare_tests tests/CompareTests.cpp ${XRI_THEME_SOURCES})
    qt_add_resources(xri_compare_tests "compare_test_theme" BIG_RESOURCES PREFIX "/"
        FILES assets/xri-theme.qss ${XRI_THEME_FONTS} ${XRI_LUCIDE_ICONS})
    qt_add_resources(xri_compare_tests "compare_test_translations" PREFIX "/i18n" BASE "${CMAKE_CURRENT_BINARY_DIR}"
        FILES ${XRI_TRANSLATIONS})
    target_include_directories(xri_compare_tests PRIVATE src)
    target_link_libraries(xri_compare_tests PRIVATE xri_compare Qt6::Test)
    if(MSVC)
        target_compile_options(xri_compare_tests PRIVATE /utf-8 /fp:strict)
        target_compile_definitions(xri_compare_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(xri_compare_tests PRIVATE -ffp-contract=off)
    endif()
    add_test(NAME compare_regression COMMAND xri_compare_tests)
    set_tests_properties(compare_regression PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;XRI_COMPARE_REAL_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/workspace/spectroscopy/results"
        TIMEOUT 120)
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
    target_link_libraries(xri_tests PRIVATE Qt6::Core ${HDF5_LIBRARIES} xri_imaging)
    if(MSVC)
        target_compile_options(xri_tests PRIVATE /utf-8)
    endif()
    add_test(NAME hdf_regression COMMAND xri_tests "${xri_test_scan}")
    qt_add_executable(xri_gui_tests tests/GuiTests.cpp src/MainWindow.cpp src/MainWindow.h
        src/WorkflowUi.cpp src/WorkflowUi.h
        src/ScientificPlot.cpp src/ScientificPlot.h src/HdfFile.cpp src/HdfFile.h
        src/CrystalRoi.cpp src/CrystalRoi.h src/RoiDialog.cpp src/RoiDialog.h)
    qt_add_resources(xri_gui_tests "lucide_icons" PREFIX "/" FILES assets/compare-spectra.svg assets/predict-spectrum.svg assets/air-scattering.svg assets/q-merge.svg ${XRI_LUCIDE_ICONS})
    target_sources(xri_gui_tests PRIVATE ${XRI_THEME_SOURCES} ${AIR_IMAGE_SOURCES})
    qt_add_resources(xri_gui_tests "test_theme_fonts" BIG_RESOURCES PREFIX "/" FILES ${XRI_THEME_FONTS})
    qt_add_resources(xri_gui_tests "theme_stylesheet" PREFIX "/" FILES assets/xri-theme.qss)
    qt_add_resources(xri_gui_tests "ui_translations" PREFIX "/i18n" BASE "${CMAKE_CURRENT_BINARY_DIR}"
        FILES ${XRI_TRANSLATIONS})
    qt_add_resources(xri_gui_tests "dabax_profiles" PREFIX "/dabax" BASE "${XRI_DABAX_DIR}"
        FILES ${XRI_DABAX_FILES})
    target_sources(xri_gui_tests PRIVATE ${ROI_DETECTION_SOURCES} ${WORKSPACE_PATH_SOURCES})
    qt_add_resources(xri_gui_tests "test_roi_reference" PREFIX "/" FILES assets/roi/ROI_20261228.json)
    if(XRI_ROI_NATIVE)
        target_compile_definitions(xri_gui_tests PRIVATE XRI_ROI_NATIVE)
        add_dependencies(xri_gui_tests XRISpot)
    endif()
    set_target_properties(xri_gui_tests PROPERTIES WIN32_EXECUTABLE FALSE)
    target_sources(xri_gui_tests PRIVATE ${SPECTROSCOPY_SOURCES} ${BOND_WIDGET_SOURCES})
    target_sources(xri_gui_tests PRIVATE ${IMAGING_UI_SOURCES})
    target_include_directories(xri_gui_tests PRIVATE src ${HDF5_INCLUDE_DIRS})
    target_link_libraries(xri_gui_tests PRIVATE Qt6::Widgets Qt6::Concurrent Qt6::Test ${HDF5_LIBRARIES} xri_imaging xri_compare xri_air_core)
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
    qt_add_executable(xri_q_merge_tests tests/QMergeTests.cpp src/CrystalRoi.cpp src/HdfFile.cpp)
    set_target_properties(xri_q_merge_tests PROPERTIES WIN32_EXECUTABLE FALSE)
    target_link_libraries(xri_q_merge_tests PRIVATE Qt6::Test xri_imaging)
    if(MSVC)
        target_compile_options(xri_q_merge_tests PRIVATE /utf-8)
    endif()
    add_test(NAME q_merge_regression COMMAND xri_q_merge_tests)
    qt_add_executable(xri_prediction_tests tests/PredictionTests.cpp
        ${PREDICTION_CORE_SOURCES} ${SPECTRUM_CORE_SOURCES} src/CrystalRoi.cpp src/HdfFile.cpp)
    qt_add_resources(xri_prediction_tests "dabax_profiles" PREFIX "/dabax" BASE "${XRI_DABAX_DIR}"
        FILES ${XRI_DABAX_FILES})
    set_target_properties(xri_prediction_tests PROPERTIES WIN32_EXECUTABLE FALSE)
    target_link_libraries(xri_prediction_tests PRIVATE xri_imaging xri_compare Qt6::Test)
    if(MSVC)
        target_compile_options(xri_prediction_tests PRIVATE /utf-8)
    endif()
    add_test(NAME prediction_regression COMMAND xri_prediction_tests)
    qt_add_executable(xri_imaging_tests tests/ImagingTests.cpp tests/ImagingFixture.h
        src/HdfFile.cpp src/HdfFile.h src/CrystalRoi.cpp src/CrystalRoi.h)
    set_target_properties(xri_imaging_tests PROPERTIES WIN32_EXECUTABLE FALSE)
    target_link_libraries(xri_imaging_tests PRIVATE xri_imaging)
    if(MSVC)
        target_compile_options(xri_imaging_tests PRIVATE /utf-8)
    endif()
    add_test(NAME imaging_regression COMMAND xri_imaging_tests)
    add_executable(xri_save_golden tests/SaveGoldenTests.cpp tests/ArtifactCatalogTests.cpp src/HdfFile.cpp src/CrystalRoi.cpp
        src/AirImageData.cpp)
    target_link_libraries(xri_save_golden PRIVATE xri_imaging xri_air_core)
    if(MSVC)
        target_compile_options(xri_save_golden PRIVATE /utf-8)
    endif()
    add_test(NAME save_golden COMMAND xri_save_golden "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/save-layout.json")
    add_test(NAME save_primitives COMMAND xri_save_golden --primitives)
    add_test(NAME artifacts_catalog COMMAND xri_save_golden --catalog)
    add_test(NAME artifacts_cover_golden COMMAND xri_save_golden "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/save-layout.json" --catalog-cover)
    add_test(NAME artifacts_declared_produced COMMAND xri_save_golden "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/save-layout.json" --catalog-declared)
    add_test(NAME artifacts_docs_fresh COMMAND xri_artifacts --check "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME artifacts_append_manifest COMMAND xri_save_golden --append-manifest)
    add_test(NAME artifacts_legacy_manifest COMMAND xri_save_golden --legacy-manifest)
    qt_add_executable(xri_sample_tests tests/SampleStoreTests.cpp src/SampleStore.cpp src/SampleStore.h src/HdfFile.cpp)
    set_target_properties(xri_sample_tests PROPERTIES WIN32_EXECUTABLE FALSE)
    target_link_libraries(xri_sample_tests PRIVATE Qt6::Test xri_imaging)
    if(MSVC)
        target_compile_options(xri_sample_tests PRIVATE /utf-8)
    endif()
    add_test(NAME sample_storage COMMAND xri_sample_tests)
    add_test(NAME sample_startup COMMAND "${CMAKE_COMMAND}" "-DAPP=$<TARGET_FILE:XRI>"
        "-DCASE_ROOT=${CMAKE_CURRENT_BINARY_DIR}/sample startup" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/CheckSampleStartup.cmake")
    set_tests_properties(sample_startup PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 90)
    add_test(NAME save_boundaries COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_CURRENT_SOURCE_DIR}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/CheckSaveBoundaries.cmake")
    set_tests_properties(save_golden PROPERTIES TIMEOUT 120)
    set_tests_properties(imaging_regression PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 120)
    set_tests_properties(hdf_regression gui_regression spectroscopy_regression PROPERTIES TIMEOUT 120)
    if(WIN32)
        # Keep transient scans and project fixtures out of the user profile.
        # Some Windows TEMP policies prevent Qt from creating a private folder.
        set(xri_test_temp "${CMAKE_CURRENT_BINARY_DIR}/test-tmp")
        file(MAKE_DIRECTORY "${xri_test_temp}")
        get_property(xri_tests DIRECTORY PROPERTY TESTS)
        set_property(TEST ${xri_tests} APPEND PROPERTY ENVIRONMENT "TMP=${xri_test_temp}" "TEMP=${xri_test_temp}")
    endif()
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
    install(FILES docs/absorption-and-concentration.md docs/direct-tomography-mode.md docs/data-layout.md docs/artifacts.json
        docs/spectrum-comparison.md docs/spectrum-prediction.md docs/q-merge.md docs/spectroscopy-air.md docs/spectroscopy-extraction.md docs/workbench.md
        docs/native-spot-roi.md
        DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/xri-tools/docs)
    install(FILES assets/lucide/LICENSE assets/lucide/LICENSE.feather
        DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/xri-tools/lucide)
    install(FILES ${XRI_FONT_LICENSES} DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/xri-tools/fonts)
    install(FILES "${XRI_DABAX_DIR}/LICENSE" "${XRI_DABAX_DIR}/xraylib-LICENSE"
        DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/xri-tools/dabax)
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
    if(WIN32)
        install(FILES assets/qt.conf DESTINATION .)
        install(FILES scripts/Start_Spectroscopy.cmd scripts/Start_Prediction.cmd scripts/Start_AirImage.cmd scripts/Start_QMerge.cmd
                DESTINATION shortcuts)
    endif()
    install(FILES docs/absorption-and-concentration.md docs/direct-tomography-mode.md docs/data-layout.md docs/artifacts.json
        docs/spectrum-comparison.md docs/spectrum-prediction.md docs/q-merge.md docs/spectroscopy-air.md docs/spectroscopy-extraction.md docs/workbench.md
        docs/native-spot-roi.md DESTINATION docs)
    install(FILES ${XRI_FOIL_PRESET_FILES} DESTINATION calibration)
    install(FILES assets/lucide/LICENSE assets/lucide/LICENSE.feather DESTINATION licenses/lucide)
    install(FILES ${XRI_FONT_LICENSES} DESTINATION licenses/fonts)
    install(FILES "${XRI_DABAX_DIR}/LICENSE" "${XRI_DABAX_DIR}/xraylib-LICENSE" DESTINATION licenses/dabax)
endif()
