# XRI 数据布局

## 工作区

工作区设定后，各流程在对应目录中保存方案和结果。工作区会话 JSON 记录目录、数据文件路径和浏览器位置。JSON 同目录及其子目录中的文件使用相对路径。

| 目录 | 内容 |
| --- | --- |
| `ROI/config`、`ROI/results` | 晶体 ROI 方案和自动识别结果 |
| `spectroscopy/config`、`spectroscopy/results` | 谱学分组配置、叠加目录和近边谱导出 |
| `imaging/config`、`imaging/results` | 成像配置和三维重建目录 |
| `ixs/config`、`ixs/results` | IXS 配置、四维体素文件及同名的辅助目录 |
| `roi-drafts`、`calibration-cache`、`geometry-cache` | ROI 草稿、薄箔标定缓存和 ROI 质心缓存 |

未设置工作区时，后三类派生文件写到系统的应用本地数据目录。结果路径在执行或导出时分配，保存成像或 IXS 配置时省略 `runtime.output_dir`。成像没有工作区和手动目标时，在样品文件旁创建唯一的结果目录。

## 结果和清单

### 产物目录表

<!-- BEGIN ARTIFACTS -->

| 作用域 | 流程 | 路径 | 格式 | schema | 清单 | 覆盖 | 产生者 | 读取者 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Result | spectroscopy | `spectrum_data.txt` | Tabular | — | Required | Never | Spectroscopy::saveResult | compare::SpectrumFile::read |
| Result | spectroscopy | `spectrum_all_data.txt` | Tabular | — | Required | Never | Spectroscopy::saveResult | SpectrumProcessingPage::loadWide |
| Result | spectroscopy | `<label>_data.txt` | Tabular | — | Optional | Never | Spectroscopy::saveResult | SpectrumProcessingPage::loadWide |
| Result | spectroscopy | `spectra.h5` | Hdf5 | `xri-spectrum-1` v1 | Required | Never | Spectroscopy::saveResult | SpectrumProcessing::load |
| Result | spectroscopy | `spectrum_info.json`<br>旧 `spectrum_info.txt` | Json | — | Required | Never | Spectroscopy::saveResult | compare::SpectrumFile::read |
| Result | spectroscopy | `spectrum_rois.txt` | Tabular | — | Required | Never | Spectroscopy::saveResult | SpectrumProcessing::load |
| Result | spectroscopy | `original_roi.roi.json` | Json | `xri-crystal-roi` v2 | Required | Never | Spectroscopy::saveResult | CrystalRois::restore |
| Result | spectroscopy | `adjusted_roi.roi.json` | Json | `xri-crystal-roi` v2 | Required | Never | Spectroscopy::saveResult | CrystalRois::restore |
| Result | spectroscopy | `spectrum_masks.json` | Json | — | Required | Never | Spectroscopy::saveResult | SpectroscopyDialog::importConfiguration |
| Result | spectroscopy | `run.json` | Json | `xri.run` v1 | Excluded | AtomicReplace | RunDirectory::commit | RunDirectory::open |
| Export | spectroscopy | `<stem>_near_edge.h5`<br>`<name>.h5` | Hdf5 | `xri-spectrum-1` v1 | Excluded | Never | SpectrumProcessing::save | SpectrumProcessing::load |
| Export | spectroscopy | `<stem>_near_edge.txt`<br>`<name>.txt` | Tabular | — | Excluded | Never | SpectrumProcessing::saveText | SpectrumProcessingPage::loadWide |
| Config | spectroscopy | `<stem>_spectroscopy_groups.config.json`<br>`<name>.config.json` | Json | `xri.spectroscopy.config` v4 | Excluded | Confirm | SpectroscopyDialog::saveConfiguration | SpectroscopyDialog::importConfiguration |
| Config | spectroscopy | `adjusted.roi.json`<br>`<stem>_adjusted_<ts>.roi.json` | Json | `xri-crystal-roi` v2 | Excluded | Confirm | SpectroscopyDialog::buildUi | CrystalRois::restore |
| Result | imaging | `reconstruction.h5` | Hdf5 | `XRI.result.v1` v1 | Required | Never | Imaging::run | ImagingDialog::loadResult |
| Result | imaging | `reconstruction_nnls.h5` | Hdf5 | `XRI.result.v1` v1 | Required | Never | Imaging::run | ImagingDialog::loadResult |
| Result | imaging | `reconstruction_tv.h5` | Hdf5 | `XRI.result.v1` v1 | Optional | Never | Imaging::run | ImagingDialog::loadResult |
| Result | imaging | `tomography_inputs.h5` | Hdf5 | `XRI.inputs.v1` v1<br>`xri.hdf5` | Required | Never | Imaging::run | ImagingDialog::loadResult |
| Result | imaging | `calibration.h5` | Hdf5 | `XRI.calibration.v1` v1 | Optional | Never | Imaging::run | ImagingDialog::loadResult |
| Result | imaging | `solver_diagnostics.h5` | Hdf5 | `xri.imaging.diagnostics` v1 | Required | Never | Imaging::run | ImagingDialog::loadResult |
| Result | imaging | `psf_models.json` | Json | — | Required | Never | Imaging::run | ImagingDialog::loadResult |
| Result | imaging | `config.resolved.json` | Json | `xri.imaging.resolved` v1 | Required | Never | Imaging::run | ImagingDialog::loadResult |
| Result | imaging | `summary.json` | Json | — | Required | Never | Imaging::run | ImagingDialog::loadResult |
| Result | imaging | `input_validation.json` | Json | — | Required | Never | Imaging::run | ImagingDialog::loadResult |
| Result | imaging | `provenance.json` | Json | — | Required | Never | Imaging::run | ImagingDialog::loadResult |
| Result | imaging | `spatial_response_verification.json` | Json | `XRI.spatial-response-verification.v1` v1 | Required | Never | Imaging::run | ImagingDialog::loadResult |
| Result | imaging | `run.log` | Text | — | Required | Never | Imaging::run | ImagingDialog::loadResult |
| Result | imaging | `run.json`<br>旧 `run_status.json` | Json | `xri.run` v1 | Excluded | AtomicReplace | RunDirectory::commit | RunDirectory::open |
| Result | imaging | `diagnostics.png` | Png | — | Optional | Never | Imaging::run | 外部图像查看器 |
| Result | imaging | `reconstruction.am` | Amira | — | Optional | Never | Imaging::run | Avizo |
| Result | imaging | `depth_validation.json` | Json | `XRI.foil-loo.v1` v1 | Appended | AtomicReplace | ImagingDialog::ImagingDialog | ImagingDialog::loadResult |
| Result | imaging | `boundary_stability.json` | Json | `XRI.boundary-stability.v1` v1 | Appended | AtomicReplace | ImagingDialog::ImagingDialog | ImagingDialog::loadResult |
| Result | imaging | `psf_model_comparison.json` | Json | `XRI.psf-comparison.v1` v1 | Appended | AtomicReplace | ImagingDialog::ImagingDialog | ImagingDialog::loadResult |
| Config | imaging | `imaging.config.json`<br>`<stem>_imaging_<ts>.config.json` | Json | `xri.imaging.config` v1 | Excluded | Confirm | ImagingDialog::buildUi | Imaging::loadConfig |
| Export | imaging | `model-rotation.gif`<br>`<name>.gif` | Gif | — | Excluded | Never | ImagingDialog::saveModelGif | 外部图像查看器 |
| Result | ixs | `<stem>_bond.h5`<br>`<name>.h5`<br>手动 `<name>.<ext>` | Hdf5 | `XRI.bond.v2` v2<br>`XRI.bond.v1` | Required | Never | BondImaging::saveV2 | BondImaging::tryLoadV2 |
| Result | ixs | `<stem>_bond_inputs/bond_inputs.h5`<br>`<name>_inputs/bond_inputs.h5`<br>旧 `<name>_inputs/tomography_inputs.h5` | Hdf5 | `xri.ixs.inputs` v1 | Required | Never | BondImaging::saveV2 | BondImaging::tryLoadV2 |
| Result | ixs | `<stem>_bond_inputs/bond_summary.json`<br>`<name>_inputs/bond_summary.json`<br>旧 `<name>_inputs/summary.json` | Json | — | Required | Never | BondImaging::saveV2 | BondImaging::tryLoadV2 |
| Result | ixs | `<stem>_bond_inputs/bond_validation.json`<br>`<name>_inputs/bond_validation.json`<br>旧 `<name>_inputs/input_validation.json` | Json | — | Required | Never | BondImaging::saveV2 | BondImaging::tryLoadV2 |
| Result | ixs | `<stem>_bond_inputs/calibration.h5`<br>`<name>_inputs/calibration.h5` | Hdf5 | `xri.ixs.calibration` v1 | Optional | Never | BondImaging::saveV2 | BondImaging::tryLoadV2 |
| Result | ixs | `<stem>_bond_inputs/run.json`<br>`<name>_inputs/run.json` | Json | `xri.run` v1 | Excluded | AtomicReplace | RunDirectory::commitBundle | RunDirectory::openAt |
| Config | ixs | `ixs.config.json`<br>`<stem>_ixs_<ts>.config.json` | Json | `xri.ixs.config` v1 | Excluded | Confirm | BondWorkspace::saveConfiguration | BondWorkspace::importConfiguration |
| Config | roi | `manual.roi.json`<br>`<stem>_manual_<ts>.roi.json` | Json | `xri-crystal-roi` v2 | Excluded | Confirm | RoiDialog::saveTo | CrystalRois::restore |
| Config | roi | `matched-spots.roi.json`<br>`<stem>_matched-spots_<ts>.roi.json` | Json | `xri-crystal-roi` v2 | Excluded | Confirm | RoiDetectionDialog::matchAndSave | CrystalRois::restore |
| Config | roi | `converted.roi.json`<br>`<stem>_converted_<ts>.roi.json` | Json | `xri-crystal-roi` v2 | Excluded | Confirm | MainWindow::convertTextRois | CrystalRois::restore |
| Result | roi | `spot-rois.json`<br>`<stem>_spot-rois_<ts>.json` | Json | `xri.roi.maskrcnn.result.v1` v1 | Optional | Never | RoiDetectionDialog::exportResult | RoiDetectionDialog::loadResultForMatching |
| Export | roi | `roi_lambda.txt` | Tabular | — | Excluded | Never | MainWindow::exportTextRois | MainWindow::convertTextRois |
| Export | roi | `roi_minipix.txt` | Tabular | — | Excluded | Never | MainWindow::exportTextRois | MainWindow::convertTextRois |
| Cache | roi | `roi-drafts/<sha256>.json` | Json | `xri-crystal-roi` v2 | Excluded | AtomicReplace | RoiDialog::saveTo | SpectroscopyDialog::loadDraft |
| Config | browser | `<name>.workspace.json` | Json | `xri.workspace.session` v1 | Excluded | Confirm | MainWindow::saveWorkspace | MainWindow::readWorkspace |
| Export | browser | `<name>_copy.<ext>`<br>`<name>.<ext>` | BinaryCopy | — | Excluded | Confirm | MainWindow::buildUi | HdfFile::inspect |
| Config | compare | `<name>.compare.json` | Json | `xri.compare.project` v1 | Excluded | AtomicReplace | compare::CompareProject::save | compare::CompareProject::load |
| Export | compare | `<name>.png` | Png | — | Excluded | Confirm | compare::exportGroup / compare::exportOverview | 外部图像查看器 |
| Export | compare | `<name>.svg` | Svg | — | Excluded | Confirm | compare::exportGroup / compare::exportOverview | 外部图像查看器 |
| Export | compare | `<name>.pdf` | Pdf | — | Excluded | Confirm | compare::exportGroup / compare::exportOverview | PDF 查看器 |
| Export | compare | `<name>.tsv` | Tabular | `xri.compare.spectra` v1 | Excluded | Confirm | compare::exportGroup | 外部表格工具 |
| State | compare | `XRICompare.language.ini` | Ini | — | Excluded | AtomicReplace | writeLanguage | readLanguage |
| State | compare | `compare/recentProjects` | SettingKey | — | Excluded | AtomicReplace | compare::ProjectWindow::remember | compare::ProjectWindow::updateRecent |
| State | compare | `compare/lastDirectory` | SettingKey | — | Excluded | AtomicReplace | compare::ProjectWindow::addFiles | compare::ProjectWindow::chooseFiles |
| Cache | imaging | `calibration-cache/<sha256>/calibration.h5` | Hdf5 | `XRI.calibration.v1` v1<br>`XRI.foil-cache.v1` | Excluded | Reuse | Imaging::run | Imaging::run |
| Cache | imaging | `calibration-cache/<sha256>/psf.h5` | Hdf5 | `xri.imaging.foil-psf` v1 | Excluded | Reuse | Imaging::run | Imaging::run |
| Cache | imaging | `calibration-cache/<sha256>.lock` | Text | — | Excluded | Reuse | Imaging::run | Imaging::run |
| Cache | ixs | `geometry-cache/<sha256>.json` | Json | — | Excluded | AtomicReplace | BondImaging::run | BondImaging::run |
| State | browser | `geometry` | SettingKey | — | Excluded | AtomicReplace | StateStore::set | StateStore::value |
| State | browser | `browser/splitterState` | SettingKey | — | Excluded | AtomicReplace | StateStore::set | StateStore::value |
| State | browser | `workspace/root` | SettingKey | — | Excluded | AtomicReplace | SavePaths::setRoot | SavePaths::root |
| State | browser | `paths/last/data`<br>旧 `lastDirectory` | SettingKey | — | Excluded | AtomicReplace | StateStore::setLastDirectory | StateStore::lastDirectory |
| State | browser | `paths/last/database`<br>旧 `databaseDirectory` | SettingKey | — | Excluded | AtomicReplace | StateStore::setLastDirectory | StateStore::lastDirectory |
| State | roi | `paths/last/roi-input`<br>旧 `roi/textImportDirectory` | SettingKey | — | Excluded | AtomicReplace | StateStore::setLastDirectory | StateStore::lastDirectory |
| State | roi | `paths/last/roi-schema`<br>旧 `roi/jsonExportSourceDirectory` | SettingKey | — | Excluded | AtomicReplace | StateStore::setLastDirectory | StateStore::lastDirectory |
| State | roi | `paths/last/roi-output`<br>旧 `roi/textExportDirectory` | SettingKey | — | Excluded | AtomicReplace | StateStore::setLastDirectory | StateStore::lastDirectory |
| State | roi | `roiDetection/python` | SettingKey | — | Excluded | AtomicReplace | StateStore::set | StateStore::value |
| State | roi | `roiDetection/weights` | SettingKey | — | Excluded | AtomicReplace | StateStore::set | StateStore::value |
| State | spectroscopy | `spectroscopy/hfTable` | SettingKey | — | Excluded | AtomicReplace | StateStore::set | StateStore::value |
| State | spectroscopy | `spectroscopy/hfComposition` | SettingKey | — | Excluded | AtomicReplace | StateStore::set | StateStore::value |
| State | any | `ui/language`<br>旧 `language` | SettingKey | — | Excluded | AtomicReplace | StateStore::saveLanguage | StateStore::language |
| State | any | `XRI.language.ini` | Ini | — | Excluded | AtomicReplace | StateStore::saveLanguage | StateStore::language |
| Test | any | `window.png` | Png | — | Excluded | AtomicReplace | main | 自动启动测试 |
| Test | ixs | `voxel.png` | Png | — | Excluded | AtomicReplace | main | 自动启动测试 |
| Test | ixs | `sections.png` | Png | — | Excluded | AtomicReplace | main | 自动启动测试 |
| Config | imaging | `<name>.calibration.h5` | Hdf5 | `XRI.prepared-foil.v1` v1 | Excluded | Never | scripts/export-foil-preset.py | Imaging::validate |
| Export | prediction | `<name>.tsv` | Tabular | — | Excluded | Confirm | prediction::writeSpectrum | compare::SpectrumFile::read |
| State | prediction | `XRIPrediction.language.ini` | Ini | — | Excluded | AtomicReplace | StateStore::saveLanguage | StateStore::language |
| State | compare | `compare-drafts/<name>.compare.json` | Json | `xri.compare.project` v1 | Excluded | AtomicReplace | compare::ProjectWindow::save | compare::CompareProject::load |
| State | compare | `compare/layout/geometry` | SettingKey | — | Excluded | AtomicReplace | compare::ProjectWindow::storeLayout | compare::ProjectWindow |
| State | compare | `compare/layout/leftWidth` | SettingKey | — | Excluded | AtomicReplace | compare::ProjectWindow::storeLayout | compare::ProjectWindow |
| State | compare | `compare/layout/rightWidth` | SettingKey | — | Excluded | AtomicReplace | compare::ProjectWindow::storeLayout | compare::ProjectWindow |
| State | compare | `compare/layout/leftCollapsed` | SettingKey | — | Excluded | AtomicReplace | compare::ProjectWindow::storeLayout | compare::ProjectWindow |
| State | compare | `compare/layout/rightCollapsed` | SettingKey | — | Excluded | AtomicReplace | compare::ProjectWindow::storeLayout | compare::ProjectWindow |
| State | compare | `compare/layout/view` | SettingKey | — | Excluded | AtomicReplace | compare::ProjectWindow::storeLayout | compare::ProjectWindow |

<!-- END ARTIFACTS -->


成像和谱学叠加目录中的 `run.json` 记录起止时间、状态与产物。IXS 的清单位于 `<名称>_inputs/run.json`，其中的路径以体素 HDF5 所在目录为基准。每项产物记录相对路径、职责、schema（文件声明时）、字节数和 SHA-256。完成态结果原子发布。已开始的运行失败或取消时，只发布对应的清单。独立近边谱导出以单文件事务发布。

谱学叠加默认把完整晶体矩阵写入 `spectrum_all_data.txt`。启用逐晶体文本导出时，也会生成各晶体的 `*_data.txt`。

配置文件的 `last_saved_results` 保存角色与绝对路径。成像使用 `reconstruction` 和 `model_gif`，IXS 使用 `volume`，谱学分组使用 `raw`、`near_edge_hdf5` 和 `near_edge_text`。打开已有结果或成功导出后，界面可用这些路径定位上次结果。

## 格式版本

各产物的 schema 与版本见[产物目录表](#产物目录表)。新写入的 HDF5 根组包含 `schema` 和 `version`。


无 schema 的成像和 IXS 方案、旧工作区会话、谱学 v1–v3 配置、无清单结果和旧 IXS 辅助文件提供只读兼容。旧成像结果由结果读取入口标识其解析配置。旧 IXS 体素仍可打开，旧辅助文件保留在原位置。计划在 v0.7 完成迁移验证后移除兼容分支。
