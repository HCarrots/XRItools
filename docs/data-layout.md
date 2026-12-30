# XRI 数据布局

## 项目与工作区

`碳边.xri` 是项目入口，`碳边.data/` 是配套工作区。新建、打开或另存均以项目为单位。项目统一管理数据浏览器、当前样品和模块、比较曲线和日志。每个样品分别保存名称和唯一标识、ROI 草稿、谱学测量和分析状态。

- `workspace.browser` 保存整个项目的导入列表、当前文件，以及各文件的数据集、坐标轴、帧位置和视图。切换样品时保持原来的浏览位置。旧项目在打开时按样品顺序合并原有列表，重复路径只保留一项，优先使用上次选中样品的视图。离线文件保留路径和视图。按 **Ctrl+S** 才会写回项目。原始探测器文件仍按路径引用。

- 工作区记录当前模块。谱学、成像、IXS 衬度分析、去空气散射和多角度 q 合并分别按样品标识记住选择。旧项目没有分模块记录时，沿用项目原来的当前样品。项目概览按模块、样品、测量类型组织，已保存的样品目录和测量标识保持不变。保存时停在 ROI 页会同时记录对应扫描和来源模块，以便重新打开后返回原分析步骤。探测器扫描离线时保留手动 ROI 方案，先打开原分析页或数据浏览。
- 每项谱学测量保留吸收边、参数、当前步骤、已完成的校准、原始谱、背景拟合及扣背景谱。无需先手工导出。数值以带版本与校验的无损压缩数据保存。载入前会检查数据尺寸和完整性。
- 成像保留参数、输入校验、重建目录、切片与模型视图。IXS 保留标定、晶体选择、分箱结果、体素、能量窗口、谱处理与衬度设置。首次保存未单独导出的四维体时，会在其所属样品下写入 HDF5。
- 比较页保存谱线数值缓存、通道、能量平移、平滑、归一化、参考谱和浏览目录。项目内谱线使用加入比较时的快照，重新处理样品不会改写已有曲线。若要比较新结果，可从谱线浏览器再次添加。
- 日志可在「项目 → 项目日志」查看，保存时也会写入 `碳边.data/project.log`。项目内日志为准。

下表路径相对于 `碳边.data/samples/样品名_标识/`。写入时创建对应子目录。

| 目录 | 内容 |
| --- | --- |
| `ROI/config` | 通用晶体 ROI 方案。自动 ROI 每次输出一份包含两台探测器的 `.roi.json` |
| `ROI/results` | 旧版单台探测器光斑报告。新识别的候选和匹配进度存入项目的 `automatic_roi` 字段 |
| `spectroscopy/results` | 手动导出的原始谱叠加结果和近边谱，测量设置与当前分析结果保存在项目中 |
| `imaging/config`、`imaging/results` | 成像配置和三维重建目录 |
| `ixs/config`、`ixs/results` | IXS 配置、四维体素文件及同名的辅助目录 |
| `roi-drafts` | 当前样品的 ROI 草稿 |

薄箔标定和几何缓存位于工作区的 `calibration-cache`、`geometry-cache`，多个样品可以复用。未设置工作区时，缓存使用系统的应用本地数据目录。成像和 IXS 配置省略 `runtime.output_dir`。样品或工作区内的源文件和结果路径尽可能相对保存，其他路径保留为绝对路径。

保存时检查文件锁和已读版本。如果其他窗口已更新项目，请用「项目另存为」保留当前编辑。首次创建或另存副本时会先暂存工作区与项目文件，成功后一起发布。更新已有项目时先写新结果，最后原子替换 `.xri`。重命名样品只改变显示名称，不会重命名已有目录或移动扫描文件。

搬迁时请一起复制 `.xri` 和同名 `.data/`，保留相对位置。另存副本会复制工作区下的 `samples/` 与 `Data/`，跳过符号链接。分析快照把文件引用保存在 `archive_files` 路径表中，因此复制工作区会更新扫描、参考文件和成像输入的路径，无需改写已计算的数值。

原始 NeXus 探测器文件、外部导入的体数据和外部参考文件按路径引用。若需携带原始扫描，可在项目建好后把扫描放入 `碳边.data/Data/` 再导入。扫描离线时仍可恢复已保存的谱线，重新提取需要相应源文件。若外部成像或四维结果离线，请恢复原路径再打开项目。

## 结果和清单

| 流程 | 文件 | 职责 |
| --- | --- | --- |
| 成像 | `reconstruction.h5`、`reconstruction_nnls.h5`、可选 `reconstruction_tv.h5` | XYZ 重建体、灵敏度与坐标轴 |
| 成像 | `calibration.h5`、`tomography_inputs.h5`、`solver_diagnostics.h5` | 标定数据、正演输入、求解诊断 |
| 成像 | `config.resolved.json`、`summary.json`、`input_validation.json`、`provenance.json` | 解析后的方案、结果摘要、输入校验和数据来源 |
| 成像 | `psf_models.json`、`spatial_response_verification.json`、`run.log` | 光斑模型、空间响应对照、进度日志 |
| IXS | `<名称>.h5` | 直接分箱后的 `[A,E,X,Y,Z]` 体素率、坐标轴、停留时间、剂量和晶体几何 |
| IXS | `<名称>_inputs/bond_inputs.h5`、`bond_summary.json`、`bond_validation.json` | 分箱的停留时间与剂量、几何摘要和输入校验 |
| IXS | `<名称>_inputs/calibration.h5` | 采用薄箔参考时记录的标定停留时间 |
| 谱学叠加 | `spectra.h5`、`spectrum_data.txt`、`spectrum_all_data.txt` | HDF5 谱、总谱及模组谱、完整逐晶体文本矩阵 |
| 谱学叠加 | `spectrum_info.json`、`spectrum_rois.txt`、ROI 方案与掩膜 | 输入和处理参数、晶体拟合、动量转移及像素选择 |
| 谱学空气本底（可选） | `spectrum_air.txt`、`spectrum_air_diagnostics.json`、`spectra.h5` 中的额外数据集 | [扣前、本底、扣后谱，逐扫描参照像素和扣除状态](spectroscopy-air.md) |
| 去空气散射 | `air_image.h5`、`comparison.png`、`candidates.csv`、`parameters.json`、`run.json`，逐帧时另有 `frames.csv` | [全场求和、弥散本底、带符号净图、预览、掩膜、候选光斑与逐帧记录](air-image.md) |
| 近边 | 独立 HDF5 或 TSV 文本 | 能损轴、信号、背底分量和扣除结果 |

成像和谱学叠加目录中的 `run.json` 记录起止时间、状态与产物。IXS 的清单位于 `<名称>_inputs/run.json`，其中的路径以体素 HDF5 所在目录为基准。每项产物记录相对路径、职责、schema（文件声明时）、字节数和 SHA-256。完成态结果原子发布。已开始的运行失败或取消时，只发布对应的清单。独立近边谱导出以单文件事务发布。

谱学叠加默认把完整晶体矩阵写入 `spectrum_all_data.txt`。启用逐晶体文本导出时，也会生成各晶体的 `*_data.txt`。

配置文件的 `last_saved_results` 记录各类结果的位置。成像使用 `reconstruction` 和 `model_gif`，IXS 使用 `volume`，谱学测量使用 `raw`、`near_edge_hdf5` 和 `near_edge_text`。打开已有结果或成功导出后，界面可用这些路径定位上次结果。

## 格式版本

| JSON schema | 版本 | 职责 |
| --- | --- | --- |
| `xri.project` | 1 | 主项目、工作区、样品、测量、分析数据、比较及日志 |
| `xri.workspace.session` | 1 / 2 | 旧版工作区导入 |
| `xri.sample` | 1 | 旧版单样品导入 |
| `xri.imaging.config` | 1 | 成像方案 |
| `xri.imaging.resolved` | 1 | 成像运行解析配置 |
| `xri.ixs.config` | 1 | IXS 方案 |
| `xri.spectroscopy.config` | 4 | 兼容已有谱学方案与最近结果 |
| `xri-crystal-roi` | 1 / 2 | 矩形 ROI 和像素掩膜 |
| `xri.run` | 1 | 运行清单 |

新写入的 HDF5 根组包含 `schema` 和 `version`。成像的标定、输入和体数据分别保留 `XRI.calibration.v1`、`XRI.inputs.v1`、`XRI.result.v1`。IXS 体素文件保留 `XRI.bond.v2`，辅助文件使用 `xri.ixs.inputs` 和 `xri.ixs.calibration`。谱使用 `xri-spectrum-1`。

无 schema 的成像和 IXS 方案、旧工作区会话、谱学 v1–v3 配置、无清单结果和旧 IXS 辅助文件提供只读兼容。旧成像结果由结果读取入口标识其解析配置。旧 IXS 体素仍可打开，旧辅助文件保留在原位置。旧样品或工作区可从「项目 → 打开项目」导入，后续保存生成新的 `.xri`，保留旧文件。

## 文件清单

[可机读的文件清单](artifacts.json)由源码中的文件类型表生成。运行目录中的每个文件都有稳定的 role 标识，重命名文件不改变已发布标识的含义。表中 Legacy 标记的记录用于解释旧版本。去空气散射单独写入 air_image 运行目录。逐帧处理时，frames.csv 与净图、候选光斑和参数一起列入 run.json。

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
| Result | roi | `spot-rois.json`<br>`<stem>_spot-rois_<ts>.json` | Json | `xri.roi.maskrcnn.result.v1` v1 | Optional | Never | Legacy spot detector | Legacy spot import |
| Export | roi | `roi_lambda.txt` | Tabular | — | Excluded | Never | MainWindow::exportTextRois | MainWindow::convertTextRois |
| Export | roi | `roi_minipix.txt` | Tabular | — | Excluded | Never | MainWindow::exportTextRois | MainWindow::convertTextRois |
| Cache | roi | `roi-drafts/<sha256>.json` | Json | `xri-crystal-roi` v2 | Excluded | AtomicReplace | RoiDialog::saveTo | SpectroscopyDialog::loadDraft |
| Config | browser | `<name>.workspace.json` | Json | `xri.workspace.session` v2 | Excluded | Confirm | MainWindow::saveWorkspace | MainWindow::readWorkspace |
| Export | browser | `<name>_copy.<ext>`<br>`<name>.<ext>` | BinaryCopy | — | Excluded | Confirm | MainWindow::buildUi | HdfFile::inspect |
| Config | compare | `<name>.compare.json` | Json | `xri.compare.project` v1 | Excluded | AtomicReplace | compare::CompareProject::save | compare::CompareProject::load |
| Export | compare | `<name>.png` | Png | — | Excluded | Confirm | compare::exportGroup / compare::exportOverview | 外部图像查看器 |
| Export | compare | `<name>.svg` | Svg | — | Excluded | Confirm | compare::exportGroup / compare::exportOverview | 外部图像查看器 |
| Export | compare | `<name>.pdf` | Pdf | — | Excluded | Confirm | compare::exportGroup / compare::exportOverview | PDF 查看器 |
| Export | compare | `<name>.tsv` | Tabular | `xri.compare.spectra` v1 | Excluded | Confirm | compare::exportGroup | 外部表格工具 |
| State | compare | `XRICompare.language.ini` | Ini | — | Excluded | AtomicReplace | Legacy XRICompare | Legacy XRICompare |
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
| State | roi | `roiDetection/python` | SettingKey | — | Excluded | AtomicReplace | Legacy detector | Legacy detector |
| State | roi | `roiDetection/weights` | SettingKey | — | Excluded | AtomicReplace | Legacy detector | Legacy detector |
| State | spectroscopy | `spectroscopy/hfTable` | SettingKey | — | Excluded | AtomicReplace | StateStore::set | StateStore::value |
| State | spectroscopy | `spectroscopy/hfComposition` | SettingKey | — | Excluded | AtomicReplace | StateStore::set | StateStore::value |
| State | any | `ui/language`<br>旧 `language` | SettingKey | — | Excluded | AtomicReplace | StateStore::saveLanguage | StateStore::language |
| State | any | `XRI.language.ini` | Ini | — | Excluded | AtomicReplace | StateStore::saveLanguage | StateStore::language |
| Test | any | `window.png` | Png | — | Excluded | AtomicReplace | main | 自动启动测试 |
| Test | ixs | `voxel.png` | Png | — | Excluded | AtomicReplace | main | 自动启动测试 |
| Test | ixs | `sections.png` | Png | — | Excluded | AtomicReplace | main | 自动启动测试 |
| Config | imaging | `<name>.calibration.h5` | Hdf5 | `XRI.prepared-foil.v1` v1 | Excluded | Never | Legacy foil calibration exporter | Imaging::validate |
| Export | prediction | `<name>.tsv` | Tabular | — | Excluded | Confirm | prediction::writeSpectrum | compare::SpectrumFile::read |
| State | prediction | `XRIPrediction.language.ini` | Ini | — | Excluded | AtomicReplace | StateStore::saveLanguage | StateStore::language |
| State | compare | `compare-drafts/<name>.compare.json` | Json | `xri.compare.project` v1 | Excluded | AtomicReplace | compare::ProjectWindow::save | compare::CompareProject::load |
| State | compare | `compare/layout/geometry` | SettingKey | — | Excluded | AtomicReplace | compare::ProjectWindow::storeLayout | compare::ProjectWindow |
| State | compare | `compare/layout/leftWidth` | SettingKey | — | Excluded | AtomicReplace | compare::ProjectWindow::storeLayout | compare::ProjectWindow |
| State | compare | `compare/layout/rightWidth` | SettingKey | — | Excluded | AtomicReplace | compare::ProjectWindow::storeLayout | compare::ProjectWindow |
| State | compare | `compare/layout/leftCollapsed` | SettingKey | — | Excluded | AtomicReplace | compare::ProjectWindow::storeLayout | compare::ProjectWindow |
| State | compare | `compare/layout/rightCollapsed` | SettingKey | — | Excluded | AtomicReplace | compare::ProjectWindow::storeLayout | compare::ProjectWindow |
| State | compare | `compare/layout/view` | SettingKey | — | Excluded | AtomicReplace | compare::ProjectWindow::storeLayout | compare::ProjectWindow |
| Config | project | `<name>.xri` | Json | `xri.project` v1 | Excluded | AtomicReplace | SampleStore::Book::saveProject | SampleStore::Book::open |
| State | project | `<name>.data/project.log` | Text | — | Excluded | AtomicReplace | SampleStore::Book::saveProject | XRI |
| Config | project | `<name>.sample.json` | Json | `xri.sample` v1 | Excluded | AtomicReplace | SampleStore::Book::saveSingle | SampleStore::Book::open |
| State | compare | `paths/last/comparison` | SettingKey | — | Excluded | AtomicReplace | StateStore::setLastDirectory | StateStore::lastDirectory |
| Result | spectroscopy | `spectrum_air.txt` | Tabular | — | Optional | Never | Spectroscopy::saveResult | XRI |
| Result | spectroscopy | `spectrum_air_diagnostics.json` | Json | — | Optional | Never | Spectroscopy::saveResult | XRI |
| Result | air_image | `air_image.h5` | Hdf5 | `xri.hdf5` v1 | Required | Never | AirImageData::save | XRI |
| Result | air_image | `parameters.json` | Json | — | Required | Never | AirImageData::save | XRI |
| Result | air_image | `candidates.csv` | Tabular | — | Required | Never | AirImageData::save | XRI |
| Result | air_image | `frames.csv` | Tabular | — | Optional | Never | AirImageData::save | XRI |
| Result | air_image | `comparison.png` | Png | — | Required | Never | AirImageData::save | XRI |
| Result | air_image | `run.json` | Json | `xri.run` v1 | Excluded | AtomicReplace | RunDirectory::commit | RunDirectory::open |
| Result | q_merge | `q_merge.h5` | Hdf5 | `xri.q_merge` v1 | Required | Never | QMerge::save | XRI |
| Result | q_merge | `parameters.json` | Json | — | Required | Never | QMerge::save | XRI |
| Result | q_merge | `q_measured.tsv` | Tabular | — | Required | Never | QMerge::save | 外部表格工具 |
| Result | q_merge | `q_estimated.tsv` | Tabular | — | Optional | Never | QMerge::save | 外部表格工具 |
| Result | q_merge | `q_bins.tsv` | Tabular | — | Required | Never | QMerge::save | 外部表格工具 |
| Result | q_merge | `q_gaps.tsv` | Tabular | — | Required | Never | QMerge::save | 外部表格工具 |
| Result | q_merge | `q_sources.tsv` | Tabular | — | Required | Never | QMerge::save | 外部表格工具 |
| Result | q_merge | `run.json` | Json | `xri.run` v1 | Excluded | AtomicReplace | RunDirectory::commit | RunDirectory::open |

<!-- END ARTIFACTS -->
