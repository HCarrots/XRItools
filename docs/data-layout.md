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
| 近边 | 独立 HDF5 或 TSV 文本 | 能损轴、信号、背底分量和扣除结果 |

成像和谱学叠加目录中的 `run.json` 记录起止时间、状态与产物。IXS 的清单位于 `<名称>_inputs/run.json`，其中的路径以体素 HDF5 所在目录为基准。每项产物记录相对路径、职责、schema（文件声明时）、字节数和 SHA-256。完成态结果原子发布。已开始的运行失败或取消时，只发布对应的清单。独立近边谱导出以单文件事务发布。

谱学叠加默认把完整晶体矩阵写入 `spectrum_all_data.txt`。启用逐晶体文本导出时，也会生成各晶体的 `*_data.txt`。

配置文件的 `last_saved_results` 保存角色与绝对路径。成像使用 `reconstruction` 和 `model_gif`，IXS 使用 `volume`，谱学分组使用 `raw`、`near_edge_hdf5` 和 `near_edge_text`。打开已有结果或成功导出后，界面可用这些路径定位上次结果。

## 格式版本

| JSON schema | 版本 | 职责 |
| --- | --- | --- |
| `xri.workspace.session` | 1 | 工作区会话 |
| `xri.imaging.config` | 1 | 成像方案 |
| `xri.imaging.resolved` | 1 | 成像运行解析配置 |
| `xri.ixs.config` | 1 | IXS 方案 |
| `xri.spectroscopy.config` | 4 | 谱学扫描分组与最近结果 |
| `xri-crystal-roi` | 1 / 2 | 矩形 ROI 和像素掩膜 |
| `xri.run` | 1 | 运行清单 |

新写入的 HDF5 根组包含 `schema` 和 `version`。成像的标定、输入和体数据分别保留 `XRI.calibration.v1`、`XRI.inputs.v1`、`XRI.result.v1`。IXS 体素文件保留 `XRI.bond.v2`，辅助文件使用 `xri.ixs.inputs` 和 `xri.ixs.calibration`。谱使用 `xri-spectrum-1`。

无 schema 的成像和 IXS 方案、旧工作区会话、谱学 v1–v3 配置、无清单结果和旧 IXS 辅助文件提供只读兼容。旧成像结果由结果读取入口标识其解析配置。旧 IXS 体素仍可打开，旧辅助文件保留在原位置。计划在 v0.7 完成迁移验证后移除兼容分支。
