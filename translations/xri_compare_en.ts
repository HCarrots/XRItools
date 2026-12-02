<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE TS>
<TS version="2.1" language="en" sourcelanguage="zh_CN">
    <context>
        <name>CompareCanvas</name>
        <message>
            <source>参考谱在共同区间没有可用除数。</source>
            <translation>The reference spectrum has no usable divisor in the overlap.</translation>
        </message>
        <message>
            <source>找不到通道 %1。</source>
            <translation>Channel %1 was not found.</translation>
        </message>
        <message>
            <source>源文件未读取。</source>
            <translation>The source file has not been read.</translation>
        </message>
        <message>
            <source>源文件缺失。</source>
            <translation>The source file is missing.</translation>
        </message>
        <message>
            <source>能区覆盖率 %1%</source>
            <translation>Energy window coverage: %1%</translation>
        </message>
        <message>
            <source>请选择有效的参考系列。</source>
            <translation>Select a valid reference series.</translation>
        </message>
    </context>
    <context>
        <name>CompareExport</name>
        <message>
            <source>图幅宽度必须在 30 至 400 mm 之间。</source>
            <translation>Figure width must be between 30 and 400 mm.</translation>
        </message>
        <message>
            <source>无法生成导出文件。</source>
            <translation>Could not create the export file.</translation>
        </message>
    </context>
    <context>
        <name>CompareNormalization</name>
        <message>
            <source>前边区内没有可用能量点。</source>
            <translation>There are no usable energy points in the pre-edge range.</translation>
        </message>
        <message>
            <source>基线区间至少需要两个可拟合的能量点。</source>
            <translation>The baseline range needs at least two energy points for a fit.</translation>
        </message>
        <message>
            <source>归一化产生非有限值。</source>
            <translation>Normalization produced a non-finite value.</translation>
        </message>
        <message>
            <source>归一化窗口或数据无效。</source>
            <translation>The normalization window or data is invalid.</translation>
        </message>
        <message>
            <source>归一化除数为零或非有限值。</source>
            <translation>The normalization divisor is zero or non-finite.</translation>
        </message>
        <message>
            <source>谱线与能区窗口无重叠（覆盖率 0%）。</source>
            <translation>The spectrum does not overlap the energy window (0% coverage).</translation>
        </message>
    </context>
    <context>
        <name>CompareProject</name>
        <message>
            <source>仅支持 xri.compare.project 版本 1。</source>
            <translation>Only version 1 of xri.compare.project is supported.</translation>
        </message>
        <message>
            <source>能区组 %1</source>
            <translation>Energy Group %1</translation>
        </message>
        <message>
            <source>项目 JSON 无效：%1</source>
            <translation>Invalid project JSON: %1</translation>
        </message>
        <message>
            <source>项目字段无效：%1</source>
            <translation>Invalid project field: %1</translation>
        </message>
    </context>
    <context>
        <name>SpectrumFile</name>
        <message>
            <source>已跳过 %1 行无效数据。</source>
            <translation>Invalid rows skipped: %1.</translation>
        </message>
        <message>
            <source>文件中没有数值强度通道。</source>
            <translation>The file has no numeric intensity channels.</translation>
        </message>
        <message>
            <source>缺少 Energy Transfer (eV) 或 Energy(eV) 列。</source>
            <translation>Missing the Energy Transfer (eV) or Energy(eV) column.</translation>
        </message>
        <message>
            <source>缺少 Intensity，请选择数值通道。</source>
            <translation>The Intensity column is missing. Select a numeric channel.</translation>
        </message>
        <message>
            <source>能量列表头重复。</source>
            <translation>The energy column header appears more than once.</translation>
        </message>
        <message>
            <source>能量已按升序排序。</source>
            <translation>Energy values were sorted in ascending order.</translation>
        </message>
        <message>
            <source>至少需要两个不同的有效能量点。</source>
            <translation>At least two distinct valid energy points are required.</translation>
        </message>
        <message>
            <source>跳过 %1/%2 行，非数值或非有限数据超过 1%。</source>
            <translation>Skipped %1 of %2 rows. More than 1% contain non-numeric or non-finite values.</translation>
        </message>
        <message>
            <source>通道表头重复：%1</source>
            <translation>Duplicate channel header: %1</translation>
        </message>
        <message>
            <source>重复能量点保留首行。</source>
            <translation>Only the first row for each duplicate energy was kept.</translation>
        </message>
    </context>
    <context>
        <name>UiLanguage</name>
        <message>
            <source>警告</source>
            <translation>Warning</translation>
        </message>
        <message>
            <source>语言已切换，本次设置无法保存。</source>
            <translation>The language changed, but the preference could not be saved.</translation>
        </message>
    </context>
    <context>
        <name>UiTheme</name>
        <message>
            <source>报错 · %1</source>
            <translation>Error · %1</translation>
        </message>
        <message>
            <source>警告 · %1</source>
            <translation>Warning · %1</translation>
        </message>
    </context>
    <context>
        <name>compare::ProjectWindow</name>
        <message>
            <source> · 无效</source>
            <translation> · Invalid</translation>
        </message>
        <message>
            <source> · 缺失</source>
            <translation> · Missing</translation>
        </message>
        <message>
            <source> · 警告</source>
            <translation> · Warning</translation>
        </message>
        <message>
            <source> 副本</source>
            <translation> Copy</translation>
        </message>
        <message>
            <source>%1 条谱无效</source>
            <translation>Invalid spectra: %1</translation>
        </message>
        <message>
            <source>%1 条谱有警告</source>
            <translation>Spectra with warnings: %1</translation>
        </message>
        <message>
            <source>%1 缺少 Intensity，请选择通道。</source>
            <translation>%1 has no Intensity column. Select a channel.</translation>
        </message>
        <message>
            <source>%1–%2 eV  ·  步长中位数 %3 eV  ·  通道 %4  ·  跳过 %5 行</source>
            <translation>%1–%2 eV  ·  Median step %3 eV  ·  Channels: %4  ·  Rows skipped: %5</translation>
        </message>
        <message>
            <source>XRICompare 项目 (*.compare.json)</source>
            <translation>XRICompare Projects (*.compare.json)</translation>
        </message>
        <message>
            <source>三角</source>
            <translation>Triangle</translation>
        </message>
        <message>
            <source>上移组</source>
            <translation>Move Group Up</translation>
        </message>
        <message>
            <source>上限须大于下限，对数 Y 的下限须大于零。</source>
            <translation>The upper limit must exceed the lower limit. For log Y, the lower limit must be positive.</translation>
        </message>
        <message>
            <source>下移组</source>
            <translation>Move Group Down</translation>
        </message>
        <message>
            <source>使用各组设置</source>
            <translation>Use Each Group's Settings</translation>
        </message>
        <message>
            <source>保存</source>
            <translation>Save</translation>
        </message>
        <message>
            <source>保存对 %1 的修改？</source>
            <translation>Save changes to %1?</translation>
        </message>
        <message>
            <source>保存导出</source>
            <translation>Save Export</translation>
        </message>
        <message>
            <source>保存项目</source>
            <translation>Save Project</translation>
        </message>
        <message>
            <source>保存项目失败</source>
            <translation>Could Not Save Project</translation>
        </message>
        <message>
            <source>倍率</source>
            <translation>Scale</translation>
        </message>
        <message>
            <source>偏移</source>
            <translation>Offset</translation>
        </message>
        <message>
            <source>关闭项目</source>
            <translation>Close Project</translation>
        </message>
        <message>
            <source>删除组</source>
            <translation>Delete Group</translation>
        </message>
        <message>
            <source>删除能区组 %1？</source>
            <translation>Delete energy group %1?</translation>
        </message>
        <message>
            <source>前边区 (eV)</source>
            <translation>Pre-edge (eV)</translation>
        </message>
        <message>
            <source>前边均值</source>
            <translation>Pre-edge mean</translation>
        </message>
        <message>
            <source>区间上限须大于下限。</source>
            <translation>The upper range limit must exceed the lower limit.</translation>
        </message>
        <message>
            <source>区间无效</source>
            <translation>Invalid Range</translation>
        </message>
        <message>
            <source>单栏 · 3.4 in</source>
            <translation>Single Column · 3.4 in</translation>
        </message>
        <message>
            <source>参考谱</source>
            <translation>Reference</translation>
        </message>
        <message>
            <source>双栏 · 7 in</source>
            <translation>Double Column · 7 in</translation>
        </message>
        <message>
            <source>反转 X</source>
            <translation>Reverse X</translation>
        </message>
        <message>
            <source>反转顺序</source>
            <translation>Reverse Order</translation>
        </message>
        <message>
            <source>取组内谱线的最低和最高能量。</source>
            <translation>Use the lowest and highest energies in the group.</translation>
        </message>
        <message>
            <source>叠加</source>
            <translation>Overlay</translation>
        </message>
        <message>
            <source>另存为</source>
            <translation>Save As</translation>
        </message>
        <message>
            <source>名称</source>
            <translation>Name</translation>
        </message>
        <message>
            <source>图宽</source>
            <translation>Figure Width</translation>
        </message>
        <message>
            <source>图宽 (mm)</source>
            <translation>Figure Width (mm)</translation>
        </message>
        <message>
            <source>圆</source>
            <translation>Circle</translation>
        </message>
        <message>
            <source>复制到另一组</source>
            <translation>Copy to Another Group</translation>
        </message>
        <message>
            <source>复制系列</source>
            <translation>Copy Series</translation>
        </message>
        <message>
            <source>复制组</source>
            <translation>Duplicate Group</translation>
        </message>
        <message>
            <source>多谱比较</source>
            <translation>Spectrum Comparison</translation>
        </message>
        <message>
            <source>对数 Y</source>
            <translation>Log Y</translation>
        </message>
        <message>
            <source>导出</source>
            <translation>Export</translation>
        </message>
        <message>
            <source>导出全部组</source>
            <translation>Export All Groups</translation>
        </message>
        <message>
            <source>导出失败</source>
            <translation>Export Failed</translation>
        </message>
        <message>
            <source>导出当前组</source>
            <translation>Export Current Group</translation>
        </message>
        <message>
            <source>峰值</source>
            <translation>Peak</translation>
        </message>
        <message>
            <source>归一化</source>
            <translation>Normalization</translation>
        </message>
        <message>
            <source>归一化设置</source>
            <translation>Normalization Settings</translation>
        </message>
        <message>
            <source>所有文件 (*)</source>
            <translation>All Files (*)</translation>
        </message>
        <message>
            <source>打开项目</source>
            <translation>Open Project</translation>
        </message>
        <message>
            <source>打开项目失败</source>
            <translation>Could Not Open Project</translation>
        </message>
        <message>
            <source>扣基线</source>
            <translation>Subtract baseline</translation>
        </message>
        <message>
            <source>新建组</source>
            <translation>New Group</translation>
        </message>
        <message>
            <source>新建项目</source>
            <translation>New Project</translation>
        </message>
        <message>
            <source>方</source>
            <translation>Square</translation>
        </message>
        <message>
            <source>无</source>
            <translation>None</translation>
        </message>
        <message>
            <source>无法重新启动 XRICompare。</source>
            <translation>Could not restart XRICompare.</translation>
        </message>
        <message>
            <source>显示</source>
            <translation>Visible</translation>
        </message>
        <message>
            <source>替换 %1？</source>
            <translation>Replace %1?</translation>
        </message>
        <message>
            <source>替换同一路径与通道的 %1？</source>
            <translation>Replace %1 with the same path and channel?</translation>
        </message>
        <message>
            <source>替换同一路径与通道的系列？</source>
            <translation>Replace the series with the same path and channel?</translation>
        </message>
        <message>
            <source>替换导出目录中已有的 %1 个文件？</source>
            <translation>Replace %1 existing files in the export folder?</translation>
        </message>
        <message>
            <source>替换系列</source>
            <translation>Replace Series</translation>
        </message>
        <message>
            <source>最近项目</source>
            <translation>Recent Projects</translation>
        </message>
        <message>
            <source>未找到谱线</source>
            <translation>No Spectra Found</translation>
        </message>
        <message>
            <source>标记</source>
            <translation>Marker</translation>
        </message>
        <message>
            <source>格式</source>
            <translation>Format</translation>
        </message>
        <message>
            <source>比值</source>
            <translation>Ratio</translation>
        </message>
        <message>
            <source>比较</source>
            <translation>Comparison</translation>
        </message>
        <message>
            <source>添加谱</source>
            <translation>Add Spectra</translation>
        </message>
        <message>
            <source>瀑布</source>
            <translation>Waterfall</translation>
        </message>
        <message>
            <source>百分比</source>
            <translation>Percent</translation>
        </message>
        <message>
            <source>目录中没有带能量列表头的谱线文件。</source>
            <translation>The folder has no spectrum files with a recognized energy column.</translation>
        </message>
        <message>
            <source>目标能区组</source>
            <translation>Destination Group</translation>
        </message>
        <message>
            <source>确认覆盖</source>
            <translation>Confirm Replacement</translation>
        </message>
        <message>
            <source>移除系列</source>
            <translation>Remove Series</translation>
        </message>
        <message>
            <source>窗口 (eV)</source>
            <translation>Window (eV)</translation>
        </message>
        <message>
            <source>窗口上限须大于下限。</source>
            <translation>The upper window limit must exceed the lower limit.</translation>
        </message>
        <message>
            <source>窗口无效</source>
            <translation>Invalid Window</translation>
        </message>
        <message>
            <source>系列</source>
            <translation>Series</translation>
        </message>
        <message>
            <source>系列归一化</source>
            <translation>Series Normalization</translation>
        </message>
        <message>
            <source>系列颜色</source>
            <translation>Series Color</translation>
        </message>
        <message>
            <source>线宽</source>
            <translation>Line Width</translation>
        </message>
        <message>
            <source>组设置 · %1 mm</source>
            <translation>Group Setting · %1 mm</translation>
        </message>
        <message>
            <source>继承组归一化</source>
            <translation>Use Group Normalization</translation>
        </message>
        <message>
            <source>继承能区组</source>
            <translation>Use Group Settings</translation>
        </message>
        <message>
            <source>网格</source>
            <translation>Grid</translation>
        </message>
        <message>
            <source>能区组</source>
            <translation>Energy Groups</translation>
        </message>
        <message>
            <source>能区组名称</source>
            <translation>Energy Group Name</translation>
        </message>
        <message>
            <source>自动</source>
            <translation>Auto</translation>
        </message>
        <message>
            <source>自定义归一化</source>
            <translation>Custom Normalization</translation>
        </message>
        <message>
            <source>语言(&amp;L)</source>
            <translation>&amp;Language</translation>
        </message>
        <message>
            <source>语言切换失败</source>
            <translation>Language Switch Failed</translation>
        </message>
        <message>
            <source>请选择</source>
            <translation>Select…</translation>
        </message>
        <message>
            <source>选择导出目录</source>
            <translation>Select Export Folder</translation>
        </message>
        <message>
            <source>选择通道</source>
            <translation>Select Channel</translation>
        </message>
        <message>
            <source>通道</source>
            <translation>Channel</translation>
        </message>
        <message>
            <source>部分谱无法添加</source>
            <translation>Some Spectra Could Not Be Added</translation>
        </message>
        <message>
            <source>重命名组</source>
            <translation>Rename Group</translation>
        </message>
        <message>
            <source>间距</source>
            <translation>Spacing</translation>
        </message>
        <message>
            <source>限定 X</source>
            <translation>Set X Limits</translation>
        </message>
        <message>
            <source>限定 Y</source>
            <translation>Set Y Limits</translation>
        </message>
        <message>
            <source>面积</source>
            <translation>Area</translation>
        </message>
        <message>
            <source>项目</source>
            <translation>Project</translation>
        </message>
        <message>
            <source>项目名称</source>
            <translation>Project Name</translation>
        </message>
        <message>
            <source>项目默认值</source>
            <translation>Project Defaults</translation>
        </message>
        <message>
            <source>颜色</source>
            <translation>Color</translation>
        </message>
        <message>
            <source>颜色 %1</source>
            <translation>Color %1</translation>
        </message>
    </context>
</TS>
