<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE TS>
<TS version="2.1" language="en" sourcelanguage="zh_CN">
    <context>
        <name>BondFigures</name>
        <message>
            <source>左键拖动旋转，滚轮缩放，双击复位</source>
            <translation>Left-drag to rotate, scroll to zoom, and double-click to reset</translation>
        </message>
        <message>
            <source>当前能量没有可显示的切片</source>
            <translation>No slice is available at the selected energy</translation>
        </message>
        <message>
            <source>Y（横向）和 X（纵向） / mm    ·    %1</source>
            <translation>Y (horizontal) and X (vertical) / mm · %1</translation>
        </message>
        <message>
            <source>当前 Y/Z 位置没有可显示的谱点</source>
            <translation>No spectrum is available at the selected Y/Z position</translation>
        </message>
        <message>
            <source>%1（能量轴）    X (mm)（位置轴）    %2（高度）</source>
            <translation>%1 (energy axis) · X (mm) (position axis) · %2 (height)</translation>
        </message>
        <message>
            <source>相对灵敏度 · X (mm)</source>
            <translation>Relative sensitivity · X (mm)</translation>
        </message>
        <message>
            <source>Y (mm) · %1 · %2</source>
            <translation>Y (mm) · %1 · %2</translation>
        </message>
        <message>
            <source>%1 · %2 · %3</source>
            <translation>%1 · %2 · %3</translation>
        </message>
        <message>
            <source>相对灵敏度 · %1</source>
            <translation>Relative sensitivity · %1</translation>
        </message>
        <message><source>X 起点 / mm</source><translation>X start (mm)</translation></message>
        <message><source>X 终点 / mm</source><translation>X end (mm)</translation></message>
        <message><source>X 范围 / mm</source><translation>X range (mm)</translation></message>
        <message><source>全范围</source><translation>Full Range</translation></message>
        <message><source>显示坐标系</source><translation>Show Axes</translation></message>
        <message><source>起止值相同时，显示最接近该位置的一层。</source><translation>Equal endpoints display the layer nearest to that position.</translation></message>
        <message><source>所选 X 范围内没有等值面。</source><translation>There is no isosurface in the selected X range.</translation></message>
    </context>
    <context>
        <name>BondVolume</name>
        <message><source>碳 K 边衬度参数或晶体选择无效。</source><translation>Invalid carbon K-edge parameters or crystal selection.</translation></message>
        <message><source>没有符合筛选条件且已标定能量零点的晶体。缺少空间分辨率时，可将最大 FWHM 设为 0。</source><translation>No energy-calibrated crystals match these filters. If resolution is unknown, set the maximum FWHM to 0.</translation></message>
        <message><source>晶体 %1 的能损范围未覆盖碳 K 边所需的 284.5 至 306 eV。</source><translation>Crystal %1 does not cover the required 284.5–306 eV energy-loss range.</translation></message>
        <message><source>晶体 %1 的碳 K 边能窗包含未覆盖通道。</source><translation>Crystal %1 has missing channels in the carbon K-edge windows.</translation></message>
        <message><source>X 轴须等间距，且平滑宽度不能超过测量范围。</source><translation>Use uniformly spaced X coordinates and a smoothing width within the measured range.</translation></message>
        <message><source>碳 K 边衬度没有有效体素，请检查计数率和强度门槛。</source><translation>No valid carbon K-edge voxels. Check count rates and intensity cutoffs.</translation></message>
        <message><source>请选择两个不同的能量。</source><translation>Select two distinct energies.</translation></message>
        <message><source>找不到输入文件：%1。</source><translation>Input file not found: %1.</translation></message>
        <message><source>输入文件已变化，请重新校验数据和晶体标定。</source><translation>Input files changed. Validate the data and recalibrate the crystals.</translation></message>
        <message><source>Hz/analyser/voxel (I0 归一, I0_ref=%1)</source><translation>Hz/analyser/voxel (I0 normalized, I0_ref=%1)</translation></message>
        <message><source>分箱数组尺寸超出系统可表示的范围。</source><translation>The binning array is too large to address on this system.</translation></message>
        <message><source>请至少采用一个通过标定的晶体。</source><translation>Select at least one calibrated crystal.</translation></message>
        <message><source>X 分箱需有 2 至 4096 箱。请调整 X 分箱间距或薄膜扫描范围。</source><translation>X must have 2 to 4096 bins. Adjust bin spacing or the foil scan range.</translation></message>
        <message><source>该能量点缺少有效采集时间。</source><translation>This energy point has no valid exposure time.</translation></message>
        <message><source>晶体 %1 的薄膜轨迹无效。</source><translation>The foil track for crystal %1 is invalid.</translation></message>
        <message><source>逐晶体分箱 %1 / %2</source><translation>Binning frames %1 / %2</translation></message>
        <message><source>计数率超出 float32 范围，请核对采集时间。</source><translation>The count rate exceeds the float32 range. Check the exposure.</translation></message>
        <message><source>逐晶体分箱完成</source><translation>Crystal binning complete</translation></message>
        <message><source>所选晶体的四维体数据无效。</source><translation>The selected crystal has invalid 4D data.</translation></message>
        <message><source>薄膜预设缺少有效采集时间，请导入原始薄膜扫描。</source><translation>The foil preset has no valid exposure. Import the raw foil scan.</translation></message>
        <message><source>扫描或 ROI 已变化，请先重新校验数据。</source><translation>The scan or ROI changed. Validate the data again.</translation></message>
        <message><source>无法打开晶体几何 TSV：%1。</source><translation>Cannot open crystal geometry TSV: %1.</translation></message>
        <message><source>晶体几何 TSV 行无效或编号重复：%1。</source><translation>Invalid or duplicate crystal geometry TSV row: %1.</translation></message>
        <message><source>晶体几何标定完成</source><translation>Crystal geometry calibrated</translation></message>
        <message><source>找不到晶体几何 TSV：%1。</source><translation>Crystal geometry TSV not found: %1.</translation></message>
        <message><source>直接分箱参数无效：分析器能量须为正数，分箱仅支持三角权重。</source><translation>Invalid direct binning settings. Use a positive analyzer energy and triangle weights.</translation></message>
        <message><source>直接分箱结果须为 [晶体, 能量, X, Y, Z]，且 X 不超过 4096 箱。</source><translation>Expected [crystal, energy, X, Y, Z] with at most 4096 X bins.</translation></message>
        <message><source>直接分箱结果尺寸无效或超出系统可表示的范围。</source><translation>The direct volume dimensions are invalid or too large to address on this system.</translation></message>
        <message><source>晶体计数率尺寸与坐标轴不一致。</source><translation>Crystal rate dimensions do not match the axes.</translation></message>
        <message><source>晶体计数率包含负值或非有限值。</source><translation>Crystal rates contain negative or nonfinite values.</translation></message>
        <message><source>直接分箱结果的采集时间、X 间距或分辨率元数据无效。</source><translation>The direct volume has invalid exposure, X spacing, or resolution metadata.</translation></message>
        <message><source>直接分箱结果的晶体几何无效。</source><translation>The direct volume has invalid crystal geometry.</translation></message>
        <message><source>直接分箱结果的晶体 ROI 无效。</source><translation>The direct volume has an invalid crystal ROI.</translation></message>
        <message><source>无法建立直接分箱中间文件目录。</source><translation>Cannot create the direct binning intermediate directory.</translation></message>
        <message><source>薄膜标定的采集时间尺寸无效。</source><translation>The foil exposure dimensions are invalid.</translation></message>
        <message><source>结果或中间文件已存在，请选择新文件名。</source><translation>The result or its intermediates already exist. Choose a new file name.</translation></message>
        <message><source>无法提交直接分箱中间文件。</source><translation>Cannot publish the direct binning intermediates.</translation></message>
        <message><source>直接分箱结果的坐标尺寸无效。</source><translation>The direct volume has invalid axis dimensions.</translation></message>
        <message><source>直接分箱结果的采集时间尺寸无效。</source><translation>The direct volume has invalid exposure dimensions.</translation></message>
        <message><source>直接分箱结果的剂量尺寸无效。</source><translation>The direct volume has invalid dose dimensions.</translation></message>
        <message><source>直接分箱结果的能量覆盖尺寸无效。</source><translation>The direct volume has invalid energy coverage dimensions.</translation></message>
        <message><source>直接分箱结果的能量覆盖标记无效。</source><translation>The direct volume has invalid energy coverage flags.</translation></message>
        <message><source>直接分箱结果的晶体编号重复。</source><translation>The direct volume contains duplicate crystal keys.</translation></message>
        <message>
            <source>此文件是旧版三维差值结果。请在数据浏览器中查看，或选择四维体素 HDF5。</source>
            <translation>This file contains a legacy 3D difference result. View it in the data browser or choose a 4D voxel HDF5 file.</translation>
        </message>
        <message>
            <source>结果数组的维数与格式不一致。</source>
            <translation>The result array dimensions do not match the format.</translation>
        </message>
        <message>
            <source>结果尺寸无效或超过 1600 万采样点。</source>
            <translation>The result dimensions are invalid or exceed 16 million samples.</translation>
        </message>
        <message>
            <source>各轴至少需要两个坐标。</source>
            <translation>Each axis requires at least two coordinates.</translation>
        </message>
        <message>
            <source>坐标轴必须有限且严格递增。</source>
            <translation>Axis coordinates must be finite and strictly increasing.</translation>
        </message>
        <message>
            <source>指定能量超出实测范围。</source>
            <translation>The selected energy is outside the measured range.</translation>
        </message>
        <message>
            <source>积分区间必须递增。</source>
            <translation>Integration bounds must be in ascending order.</translation>
        </message>
        <message>
            <source>积分区间包含未收敛通道或超出参考轮廓覆盖。</source>
            <translation>The integration range includes unconverged channels or extends beyond the reference profile.</translation>
        </message>
        <message>
            <source>积分区间包含未收敛通道，请选择连续的已收敛能区。</source>
            <translation>The integration range includes unconverged channels. Select a continuous range of converged channels.</translation>
        </message>
        <message>
            <source>无法在输出目录建立临时文件。</source>
            <translation>Could not create a temporary file in the output directory.</translation>
        </message>
        <message>
            <source>康普顿截面修正无效。</source>
            <translation>Invalid Compton cross-section correction.</translation>
        </message>
        <message>
            <source>幅度匹配区间需要完整覆盖和正的宽谱积分。</source>
            <translation>The scaling range requires full coverage and a positive integral of the wide-range spectrum.</translation>
        </message>
        <message>
            <source>四维结果与坐标或诊断尺寸不一致。</source>
            <translation>The 4D result does not match the coordinate or diagnostic dimensions.</translation>
        </message>
        <message>
            <source>结果文件已存在，请选择新文件名。</source>
            <translation>The result file already exists. Choose a new filename.</translation>
        </message>
        <message>
            <source>诊断 PNG 已存在，请选择新的结果文件名。</source>
            <translation>The diagnostic PNG already exists. Choose a new result filename.</translation>
        </message>
        <message>
            <source>无法写入诊断 PNG。</source>
            <translation>Could not write the diagnostic PNG.</translation>
        </message>
        <message>
            <source>无法提交诊断 PNG。</source>
            <translation>Could not finalize the diagnostic PNG.</translation>
        </message>
        <message>
            <source>无法提交四维结果文件。</source>
            <translation>Could not finalize the 4D result file.</translation>
        </message>
        <message>
            <source>四维结果坐标或诊断尺寸不一致。</source>
            <translation>The 4D result does not match the coordinate or diagnostic dimensions.</translation>
        </message>
        <message>
            <source>无效的 X 灵敏度。</source>
            <translation>Invalid X sensitivity.</translation>
        </message>
        <message>
            <source>无效的通道收敛标记。</source>
            <translation>Invalid channel convergence flags.</translation>
        </message>
        <message>
            <source>无法识别四维结果版本。</source>
            <translation>Unrecognized 4D result version.</translation>
        </message>
        <message>
            <source>处理能量轴与四维结果不一致。</source>
            <translation>The processing energy axis does not match the 4D result.</translation>
        </message>
        <message>
            <source>拟合或归一化能区必须递增。</source>
            <translation>Fitting or normalization bounds must be in ascending order.</translation>
        </message>
        <message>
            <source>康普顿参考与重建能量轴不一致。</source>
            <translation>The Compton reference does not match the reconstructed energy axis.</translation>
        </message>
        <message>
            <source>背底能区至少需要两个已收敛且有参考覆盖的能量点。</source>
            <translation>The background range requires at least two converged energy points covered by the reference.</translation>
        </message>
        <message>
            <source>所选参数未生成有效体素谱，请检查能区、参考覆盖和积分面积。</source>
            <translation>These settings produced no valid voxel spectra. Check the energy range, reference coverage, and integrated area.</translation>
        </message>
        <message>
            <source>能量轴与四维结果不一致。</source>
            <translation>The energy axis does not match the 4D result.</translation>
        </message>
        <message>
            <source>指定能量所需的通道未收敛，请选择已收敛通道。</source>
            <translation>A channel required for the selected energy did not converge. Select a converged channel.</translation>
        </message>
        <message>
            <source>等值面输入无效。</source>
            <translation>Invalid isosurface input.</translation>
        </message>
        <message>
            <source>请检查 Z 切片、分析器能量和系数阈值。</source>
            <translation>Check the Z slice, analyzer energy, and coefficient threshold.</translation>
        </message>
        <message>
            <source>参考谱的能量与强度长度不一致。</source>
            <translation>The energy and intensity arrays in the reference spectrum have different lengths.</translation>
        </message>
        <message>
            <source>拟合能区须位于两条参考谱共同覆盖的能量范围内。</source>
            <translation>The fitting range must be covered by both reference spectra.</translation>
        </message>
        <message>
            <source>拟合能区的参考谱含缺失强度。</source>
            <translation>The reference spectrum has missing intensity values within the fitting range.</translation>
        </message>
        <message>
            <source>两条参考谱与样品的共同拟合能区内至少需要五个已收敛通道。</source>
            <translation>At least five converged channels are required in the fitting range shared by both references and the sample.</translation>
        </message>
        <message>
            <source>参考谱在拟合能区内没有有效强度。</source>
            <translation>The reference spectrum has no valid intensity in the fitting range.</translation>
        </message>
        <message>
            <source>参考谱和线性背底在所选能区内无法独立区分。</source>
            <translation>The reference spectra and linear background cannot be distinguished independently in the selected range.</translation>
        </message>
        <message>
            <source>当前切片没有覆盖完整拟合能区的有效体素。</source>
            <translation>No valid voxels in this slice cover the full fitting range.</translation>
        </message>
        <message><source>四维体素数据或灵敏度维度不匹配。</source><translation>4D volume or sensitivity dimensions do not match.</translation></message>
        <message><source>请选择两个不同且有效的能量通道。</source><translation>Select two distinct, valid energy channels.</translation></message>
        <message><source>所选通道未收敛，无法计算浓度比。</source><translation>A selected channel did not converge.</translation></message>
        <message><source>分母下限须为正且有限。</source><translation>The denominator floor must be positive and finite.</translation></message>
        <message><source>浓度比通道索引须为非负整数。</source><translation>Concentration channel indices must be nonnegative integers.</translation></message>
        <message>
            <source>无法读取输入文件：%1。</source>
            <translation>Cannot read input file %1.</translation>
        </message>
        <message>
            <source>晶体几何 TSV 第 %1 行无效：%2。</source>
            <translation>Invalid crystal geometry TSV row %1 for %2.</translation>
        </message>
        <message>
            <source>晶体 %1 的 q 与分析器能量不自洽，无法反推散射角。</source>
            <translation>Crystal %1 has incompatible q and analyzer energy. Check the scattering angle inputs.</translation>
        </message>
        <message>
            <source>晶体 %1 的 q 换算角与 2θ 相差超过 2°。</source>
            <translation>For crystal %1, the angle inferred from q differs from 2θ by more than 2°.</translation>
        </message>
        <message>
            <source>计算 ROI 质心</source>
            <translation>Compute ROI centroids</translation>
        </message>
        <message>
            <source>晶体 %1 的 ROI 质心无法计算。请检查 ROI 计数，或选择其他锚点。</source>
            <translation>Cannot compute the ROI centroid for crystal %1. Check the ROI counts or choose a different anchor.</translation>
        </message>
        <message>
            <source>晶体 %1 的几何轨迹无效。</source>
            <translation>Crystal %1 has an invalid geometry trajectory.</translation>
        </message>
        <message>
            <source>X 分箱需有 2 至 4096 箱。请调整 X 分箱间距或 ROI 范围。</source>
            <translation>X needs 2 to 4096 bins. Adjust the bin spacing or ROI extent.</translation>
        </message>
        <message>
            <source>相对深度原点与分箱步长的数量级差异过大。</source>
            <translation>The depth origin is too large for the bin spacing.</translation>
        </message>
        <message>
            <source>参考扫描与解析参数没有可用于标定 M 的共同晶体。</source>
            <translation>The reference scan and analytic parameters have no crystal in common for fitting M.</translation>
        </message>
        <message>
            <source>晶体 %1 的显式斜率只能用于参数表模式。</source>
            <translation>Use Slope Table mode to supply explicit slopes for crystal %1.</translation>
        </message>
        <message>
            <source>晶体 %1 缺少散射角。请提供 2θ，或提供 q 与分析器能量。</source>
            <translation>Crystal %1 needs a scattering angle. Supply 2θ or q and analyzer energy.</translation>
        </message>
        <message>
            <source>晶体 %1 的位移斜率无效。请检查散射角或参数表斜率。</source>
            <translation>Crystal %1 has invalid displacement slopes. Check the scattering angle or table slopes.</translation>
        </message>
        <message>
            <source>晶体 %1 的空间 FWHM 超出有效范围。</source>
            <translation>Crystal %1 has an invalid spatial FWHM.</translation>
        </message>
        <message>
            <source>晶体几何 TSV 路径冲突。请只填写 geometry_table。</source>
            <translation>The crystal geometry TSV paths conflict. Specify geometry_table only.</translation>
        </message>
        <message>
            <source>参考扫描模式需要薄膜 NeXus 文件。</source>
            <translation>Reference Scan mode needs a foil NeXus file.</translation>
        </message>
        <message>
            <source>直接分箱参数无效：%1。</source>
            <translation>Invalid direct binning parameter %1.</translation>
        </message>
        <message>
            <source>用参考扫描标定 M 时，请选择几何参考扫描。</source>
            <translation>Select a geometry reference scan to fit M.</translation>
        </message>
        <message><source>晶体 %1 缺少标准模组编号，例如 VU-C1。请检查 ROI 标签。</source><translation>Crystal %1 needs a standard module label such as VU-C1. Check the ROI label.</translation></message>
        <message><source>样品扫描缺少模组 %1 的角度。请在散射几何中补填该模组角度。</source><translation>The sample scan has no angle for module %1. Enter that module angle in Scattering Geometry.</translation></message>
    </context>
    <context>
        <name>BondWorkspace</name>
        <message>
            <source>返回衬度分析</source>
            <translation>Back to IXS</translation>
        </message>
        <message>
            <source>四维结果不可用，已保留标定和结果路径：%1</source>
            <translation>4D results unavailable. Calibration and result path retained: %1</translation>
        </message>
        <message>
            <source>无法创建四维结果目录：%1</source>
            <translation>Cannot create a 4D results directory: %1</translation>
        </message>
        <message>
            <source>项目的四维结果无法载入：%1</source>
            <translation>Cannot load the project's 4D results: %1</translation>
        </message>
        <message>
            <source>已载入四维结果，部分显示参数无法恢复：%1</source>
            <translation>Loaded 4D results. Some display settings could not be restored: %1</translation>
        </message>
        <message><source>碳 K 边双衬度</source><translation>Carbon K-edge contrast</translation></message>
        <message><source>灰色填充金刚石样谱线</source><translation>Shade diamond-like spectra gray</translation></message>
        <message><source>按全部晶体筛选后的原始谱定位，沿用第 5 步碳 K 边参数。填充不改变当前谱线。</source><translation>Locate layers using raw spectra filtered from all crystals with step 5 carbon K-edge settings. Shading preserves the displayed spectra.</translation></message>
        <message><source>302 eV 谷深 ≥</source><translation>302 eV dip ≥</translation></message>
        <message><source>金刚石样 · 谷深 ≥ %1% · %2 层</source><translation>Diamond-like · dip ≥ %1% · %2 layers</translation></message>
        <message><source> · X = %1 mm</source><translation> · X = %1 mm</translation></message>
        <message><source> · X = %1–%2 mm</source><translation> · X = %1–%2 mm</translation></message>
        <message><source>定位用 %1 个晶体的原始谱
已填灰 %2 / %3 层</source><translation>Mask from %1 raw spectra
Shaded %2 of %3 layers</translation></message>
        <message><source>请检查瀑布图的 Y、Z 索引和 X 范围。</source><translation>Check the waterfall Y and Z indices and X range.</translation></message>
        <message><source>按 302 eV 谱谷聚焦 X 范围</source><translation>Focus X on the 302 eV dip</translation></message>
        <message><source>碳 K 边等值面设置已更改，请点击「生成等值面」。</source><translation>Carbon K-edge levels changed. Click Generate isosurface to update.</translation></message>
        <message><source>原能量设置不适用，已重置为当前能区的默认值。</source><translation>Previous settings unavailable. Restored defaults for this energy range.</translation></message>
        <message><source>没有达到谷深阈值的体素，X 范围保持不变。</source><translation>No voxels reach the dip threshold. X range unchanged.</translation></message>
        <message><source>最大 FWHM / mm</source><translation>Max FWHM / mm</translation></message>
        <message><source>最低计数率 / Hz</source><translation>Min rate / Hz</translation></message>
        <message><source>X 平滑 σ / mm</source><translation>X smoothing σ / mm</translation></message>
        <message><source>分母下限 / %</source><translation>Denominator floor / %</translation></message>
        <message><source>关闭</source><translation>Off</translation></message>
        <message><source>按能量零点对齐原始计数率，求和后沿 X 平滑。分母下限以各参照强度的峰值为基准。</source><translation>Raw count rates are aligned by the energy zeros, summed, then smoothed along X. The floor is a percentage of each reference intensity maximum.</translation></message>
        <message><source>原始谱 · 筛选后 %1 个晶体</source><translation>Raw spectra · %1 crystals after filtering</translation></message>
        <message><source>302 eV 谱谷深度 (%)</source><translation>302 eV dip depth (%)</translation></message>
        <message><source>橙 · 302 谷深 / %</source><translation>Orange · 302 dip / %</translation></message>
        <message><source>蓝 · 285/292 / %</source><translation>Blue · 285/292 / %</translation></message>
        <message><source>橙 · 金刚石样谱谷 %1%</source><translation>Orange · Diamond-like dip %1%</translation></message>
        <message><source>    蓝 · 石墨样 285/292 比值 %1%</source><translation>    Blue · Graphite-like 285/292 ratio %1%</translation></message>
        <message><source>能量点</source><translation>Energy point</translation></message>
        <message><source>能量损失 (eV)</source><translation>Energy loss (eV)</translation></message>
        <message><source>%1 · %2 至 %3</source><translation>%1 · %2 to %3</translation></message>
        <message><source>范围 %1 至 %2</source><translation>Range %1 to %2</translation></message>
        <message><source>有效体素 %1 / %2</source><translation>Valid voxels %1 / %2</translation></message>
        <message><source>请先选择单晶体。</source><translation>Select an individual crystal first.</translation></message>
        <message><source>上一晶体</source><translation>Previous crystal</translation></message>
        <message><source>下一晶体</source><translation>Next crystal</translation></message>
        <message><source>%1 平均</source><translation>%1 mean</translation></message>
        <message><source>全晶体平均</source><translation>All-crystal mean</translation></message>
        <message><source>原始平均谱</source><translation>Raw mean spectrum</translation></message>
        <message><source> · 定位晶体 %1</source><translation> · Locator crystal %1</translation></message>
        <message><source>面积归一强度 (1/eV)</source><translation>Area-normalized intensity (1/eV)</translation></message>
        <message><source>按 q 分流扣除</source><translation>q-dependent subtraction</translation></message>
        <message><source>%1已应用于平均谱。</source><translation>%1 applied to the mean spectrum.</translation></message>
        <message><source>所选平均谱没有可处理的能量点。</source><translation>The selected mean spectrum has no usable energy points.</translation></message>
        <message><source>%1 · 缺少能量零点标定</source><translation>%1 · No calibrated energy zero</translation></message>
        <message><source>%1 · 没有共有能损区间</source><translation>%1 · No shared energy-loss interval</translation></message>
        <message><source>%1 · %2 / %3 个晶体</source><translation>%1 · %2 of %3 crystals</translation></message>
        <message><source> · 原始谱含未收敛通道</source><translation> · Raw spectrum includes unconverged channels</translation></message>
        <message><source>高级</source><translation>Advanced</translation></message>
        <message><source>计算线程</source><translation>Compute threads</translation></message>
        <message><source>2 标定与晶体</source><translation>2 Calibration and Crystals</translation></message>
        <message><source>3 逐晶体分箱</source><translation>3 Binning by Crystal</translation></message>
        <message><source>4 四维结果与体素谱</source><translation>4 4D Result and Voxel Spectra</translation></message>
        <message><source>5 三维结果分析</source><translation>5 3D Results</translation></message>
        <message><source>直接分箱结果使用所选晶体的分析器能量。</source><translation>Direct binning uses the energy of the selected analyzer.</translation></message>
        <message><source>X 分箱间距 / mm</source><translation>X bin spacing / mm</translation></message>
        <message><source>三角权重</source><translation>Triangle</translation></message>
        <message><source>分箱权重</source><translation>Binning weights</translation></message>
        <message><source>I0 归一</source><translation>I0 normalization</translation></message>
        <message><source>选择晶体几何</source><translation>Select Crystal Geometry</translation></message>
        <message><source>晶体几何 TSV</source><translation>Crystal geometry TSV</translation></message>
        <message><source>弹性峰扫描</source><translation>Elastic scan</translation></message>
        <message><source>可选</source><translation>Optional</translation></message>
        <message><source>必填</source><translation>Required</translation></message>
        <message><source>当前晶体尚未标定能量零点。</source><translation>The selected crystal has no calibrated energy zero.</translation></message>
        <message><source>备用分析器能量 / keV</source><translation>Fallback analyzer energy / keV</translation></message>
        <message><source>分析器 / keV</source><translation>Analyzer / keV</translation></message>
        <message><source>散射角 / °</source><translation>Scattering angle / °</translation></message>
        <message><source>轨迹 RMS / 像素</source><translation>Track RMS / pixels</translation></message>
        <message><source>采用</source><translation>Use</translation></message>
        <message><source>几何标定</source><translation>Calibrate Geometry</translation></message>
        <message><source>能量通道 / keV</source><translation>Energy channel / keV</translation></message>
        <message><source>计数</source><translation>Counts</translation></message>
        <message><source>采集时间 / s</source><translation>Exposure / s</translation></message>
        <message><source>覆盖</source><translation>Covered</translation></message>
        <message><source>开始分箱</source><translation>Bin Crystals</translation></message>
        <message><source>请先完成逐晶体分箱，或打开已有结果。</source><translation>Bin the crystals or open a saved result.</translation></message>
        <message><source>请先校验数据。</source><translation>Validate the input data first.</translation></message>
        <message><source>请先完成几何标定并采用至少一个晶体。</source><translation>Calibrate the geometry and select at least one crystal.</translation></message>
        <message><source>X 分箱间距须为正数。</source><translation>X bin spacing must be positive.</translation></message>
        <message><source>分析器能量须为正数。</source><translation>Analyzer energy must be positive.</translation></message>
        <message><source>正在标定晶体几何…</source><translation>Calibrating crystal geometry…</translation></message>
        <message><source>晶体几何标定完成。</source><translation>Crystal geometry calibrated.</translation></message>
        <message><source>正在逐晶体分箱…</source><translation>Binning each crystal…</translation></message>
        <message><source>逐晶体分箱完成。</source><translation>Crystal binning complete.</translation></message>
        <message><source>逐晶体分箱已完成，尚未保存。</source><translation>Binning finished. The result is unsaved.</translation></message>
        <message><source>旧格式（联合反演）</source><translation>Legacy format (joint inversion)</translation></message>
        <message><source>计数率数组 %1 MiB · 预计峰值 %2 MiB</source><translation>Rate array %1 MiB · estimated peak %2 MiB</translation></message>
        <message><source>X 分箱间距 %1 mm · 薄膜 FWHM 中位数 %2 mm</source><translation>X spacing %1 mm · median foil FWHM %2 mm</translation></message>
        <message><source>%1 · %2 · X 分箱 %3 mm · 覆盖 %4 / %5</source><translation>%1 · %2 · X spacing %3 mm · coverage %4 / %5</translation></message>
        <message><source> · 通道未覆盖</source><translation> · channel uncovered</translation></message>
        <message><source> · 越界丢弃 %1 计数</source><translation> · %1 counts outside X range</translation></message>
        <message><source>是</source><translation>Yes</translation></message>
        <message><source>否</source><translation>No</translation></message>
        <message><source>边前归一化浓度</source><translation>Pre-edge-normalized concentration</translation></message>
        <message><source>用两个已经重建的原始通道计算差值与边前强度的比值。论文式 (15) 另拟合晶体增益。</source><translation>Divide the difference of two reconstructed channels by the pre-edge intensity. Equation (15) fits separate crystal gains.</translation></message>
        <message><source>边前通道</source><translation>Pre-edge channel</translation></message>
        <message><source>边上通道</source><translation>On-edge channel</translation></message>
        <message><source>分母下限</source><translation>Denominator floor</translation></message>
        <message><source>相对浓度（无量纲）</source><translation>Relative concentration (dimensionless)</translation></message>
        <message><source>正在计算浓度比…</source><translation>Calculating concentration ratio…</translation></message>
        <message><source>边前 %1 keV · 边上 %2 keV · 分母下限 %3</source><translation>Pre-edge %1 keV · On-edge %2 keV · Floor %3</translation></message>
        <message><source>%1 · 有效体素 %2 / %3</source><translation>%1 · Valid voxels %2 / %3</translation></message>
        <message><source>谱图设置</source><translation>Plot Settings</translation></message>
        <message><source>图像设置</source><translation>Image Settings</translation></message>
        <message><source>显示方式</source><translation>Display Mode</translation></message>
        <message><source>处理方式</source><translation>Processing Method</translation></message>
        <message><source>上一步</source><translation>Previous</translation></message>
        <message><source>下一步</source><translation>Next</translation></message>
        <message><source>取消计算</source><translation>Cancel Calculation</translation></message>
        <message><source>保存积分谱正演诊断</source><translation>Save integrated-spectrum diagnostics</translation></message>
        <message>
            <source>选择 XRI 四维体素结果</source>
            <translation>Select an XRI 4D Voxel Result</translation>
        </message>
        <message>
            <source>正在打开四维体素结果…</source>
            <translation>Opening the 4D voxel result…</translation>
        </message>
        <message>
            <source>校验数据</source>
            <translation>Validate Data</translation>
        </message>
        <message>
            <source>请先完成第 4 步四维体素重建，或在第 1 步打开已有结果。</source>
            <translation>Complete Step 4 to reconstruct the 4D voxels, or open an existing result in Step 1.</translation>
        </message>
        <message>
            <source>请先在第 1 步校验数据。</source>
            <translation>Validate the data in Step 1 first.</translation>
        </message>
        <message>
            <source>请先完成第 2 步 ROI 标定。</source>
            <translation>Complete the ROI calibration in Step 2 first.</translation>
        </message>
        <message>
            <source>请先在第 3 步确认晶体。</source>
            <translation>Confirm the crystals in Step 3 first.</translation>
        </message>
        <message>
            <source>输入校验记录</source>
            <translation>Input Validation Log</translation>
        </message>
        <message>
            <source>用薄膜标定晶体的空间响应，用样品积分谱拟合相对增益。两条路线共用这套模型。</source>
            <translation>Calibrate each crystal's spatial response with the foil and fit relative gains from the integrated sample signal. Both routes use this model.</translation>
        </message>
        <message>
            <source>ROI 标定参数</source>
            <translation>ROI Calibration Settings</translation>
        </message>
        <message>
            <source>晶体编号</source>
            <translation>Crystal ID</translation>
        </message>
        <message>
            <source>晶体标定</source>
            <translation>Crystal Calibration</translation>
        </message>
        <message>
            <source>标定记录</source>
            <translation>Calibration Log</translation>
        </message>
        <message>
            <source>1. 逐能量反投影</source>
            <translation>1. Per-Energy Back-Projection</translation>
        </message>
        <message>
            <source>2. 四维体素求解</source>
            <translation>2. 4D Voxel Solve</translation>
        </message>
        <message>
            <source>入射能量 / keV</source>
            <translation>Incident Energy / keV</translation>
        </message>
        <message>
            <source>保存原始四维体素 HDF5</source>
            <translation>Save Raw 4D Voxels as HDF5</translation>
        </message>
        <message>
            <source>未启用</source>
            <translation>Disabled</translation>
        </message>
        <message>
            <source>四维体素的双能量差值 S(Eb) − S(Ea)</source>
            <translation>Dual-Energy Difference from 4D Voxels S(Eb) − S(Ea)</translation>
        </message>
        <message>
            <source>区间积分强度</source>
            <translation>Energy-Interval Integral</translation>
        </message>
        <message>
            <source>积分下限</source>
            <translation>Lower bound</translation>
        </message>
        <message>
            <source>积分上限</source>
            <translation>Upper bound</translation>
        </message>
        <message>
            <source>四维体素已求解，尚未保存。</source>
            <translation>4D voxels have been solved and are unsaved.</translation>
        </message>
        <message>
            <source>结果文件：%1</source>
            <translation>Result File: %1</translation>
        </message>
        <message>
            <source>返回第 2 步更新标定</source>
            <translation>Back to Step 2 to Update Calibration</translation>
        </message>
        <message>
            <source>晶体选择或空间参数已变更，请更新 ROI 标定。</source>
            <translation>Crystal selection or spatial settings changed. Update the ROI calibration.</translation>
        </message>
        <message>
            <source>正在载入或计算 ROI 标定…</source>
            <translation>Loading or calculating ROI calibration…</translation>
        </message>
        <message>
            <source>正在写入 HDF5 结果…</source>
            <translation>Writing the HDF5 result…</translation>
        </message>
        <message>
            <source>四维结果已保存。</source>
            <translation>4D result saved.</translation>
        </message>
        <message>
            <source>网格 %1 × %2 × %3 · ΔX %4 mm · 采用 %5 块晶体 · 拒绝 %6 块 · 增益 %7 · 积分谱 NNLS %8</source>
            <translation>Grid %1 × %2 × %3 · ΔX %4 mm · %5 accepted crystals · %6 rejected · gain fit %7 · integrated NNLS %8</translation>
        </message>
        <message>
            <source>固定高斯</source>
            <translation>Fixed Gaussian</translation>
        </message>
        <message>
            <source>随 X 变化的高斯</source>
            <translation>X-Dependent Gaussian</translation>
        </message>
        <message>
            <source>实测模板</source>
            <translation>Measured Template</translation>
        </message>
        <message>
            <source>显示数据</source>
            <translation>Display data</translation>
        </message>
        <message>
            <source>原始体素</source>
            <translation>Raw voxels</translation>
        </message>
        <message>
            <source>能量通道</source>
            <translation>Energy channel</translation>
        </message>
        <message>
            <source>载入已有方案…</source>
            <translation>Load existing configuration…</translation>
        </message>
        <message>
            <source>保存当前配置…</source>
            <translation>Save current configuration…</translation>
        </message>
        <message>
            <source>查看已有结果…</source>
            <translation>View existing results…</translation>
        </message>
        <message>
            <source>请先选择样品文件。</source>
            <translation>Select a sample file first.</translation>
        </message>
        <message>
            <source>结果与诊断</source>
            <translation>Results and diagnostics</translation>
        </message>
        <message>
            <source>浏览…</source>
            <translation>Browse…</translation>
        </message>
        <message>
            <source>新结果文件</source>
            <translation>New result file</translation>
        </message>
        <message>
            <source>选择 HDF5 保存位置</source>
            <translation>Choose an HDF5 output path</translation>
        </message>
        <message>
            <source>保存积分谱的各晶体正演矩阵、预测和残差</source>
            <translation>Save per-crystal forward matrices, predictions, and residuals for the integrated spectrum</translation>
        </message>
        <message>
            <source>保存积分谱诊断 PNG</source>
            <translation>Save integrated-spectrum diagnostics as PNG</translation>
        </message>
        <message>
            <source>四维重建诊断</source>
            <translation>4D reconstruction diagnostics</translation>
        </message>
        <message>
            <source>校验输入并设置谱处理</source>
            <translation>Validate inputs and set up spectral processing</translation>
        </message>
        <message>
            <source>1 数据与 ROI</source>
            <translation>1 Data and ROI</translation>
        </message>
        <message>
            <source>谱处理与差值投影</source>
            <translation>Spectral processing and difference projection</translation>
        </message>
        <message>
            <source>探测器谱按 I₀ × 曝光归一化。选择扣背底方法后，计算 S(Eb) − S(Ea)。</source>
            <translation>Detector spectra are normalized by I₀ × exposure. Choose a background method, then calculate S(Eb) − S(Ea).</translation>
        </message>
        <message>
            <source>起点:终点，可填多段</source>
            <translation>Start:end, multiple ranges allowed</translation>
        </message>
        <message>
            <source>宽谱与康普顿参数…</source>
            <translation>Wide-range spectrum and Compton settings…</translation>
        </message>
        <message>
            <source>纳入</source>
            <translation>Include</translation>
        </message>
        <message>
            <source>晶体</source>
            <translation>Crystal</translation>
        </message>
        <message>
            <source>ROI 像素</source>
            <translation>ROI pixels</translation>
        </message>
        <message>
            <source>晶体 ROI</source>
            <translation>Crystal ROIs</translation>
        </message>
        <message>
            <source>校验与计算记录</source>
            <translation>Validation and processing log</translation>
        </message>
        <message>
            <source>Y / mm</source>
            <translation>Y / mm</translation>
        </message>
        <message>
            <source>空间反演</source>
            <translation>Spatial inversion</translation>
        </message>
        <message>
            <source>自动（按薄膜标定）</source>
            <translation>Automatic (from foil calibration)</translation>
        </message>
        <message>
            <source>X 网格步长 / mm</source>
            <translation>X grid spacing / mm</translation>
        </message>
        <message>
            <source>反演三维衬度并保存</source>
            <translation>Reconstruct and save 3D contrast</translation>
        </message>
        <message>
            <source>计算差值投影后可开始反演。</source>
            <translation>Calculate the difference projection before reconstruction.</translation>
        </message>
        <message>
            <source>重建四维体素并保存</source>
            <translation>Reconstruct and save 4D voxels</translation>
        </message>
        <message>
            <source>使用所有能量通道重建四维体素，用于体素谱和参考谱拟合。</source>
            <translation>Use all energy channels to reconstruct the 4D volume for voxel spectra and reference fitting.</translation>
        </message>
        <message>
            <source>2 谱学处理与空间信息重建</source>
            <translation>2 Spectral Processing and Spatial Reconstruction</translation>
        </message>
        <message>
            <source>空间索引</source>
            <translation>Spatial index</translation>
        </message>
        <message>
            <source>图形</source>
            <translation>Plot</translation>
        </message>
        <message>
            <source>三维曲面</source>
            <translation>3D surface</translation>
        </message>
        <message>
            <source>谱线瀑布</source>
            <translation>Spectral waterfall</translation>
        </message>
        <message>
            <source>使用能量损失 (eV)</source>
            <translation>Use energy loss (eV)</translation>
        </message>
        <message>
            <source>待输入</source>
            <translation>Input required</translation>
        </message>
        <message>
            <source>分析器参考 / keV</source>
            <translation>Analyzer reference / keV</translation>
        </message>
        <message>
            <source>逐体素线性扣除</source>
            <translation>Linear background subtraction per voxel</translation>
        </message>
        <message>
            <source>按 q 分流（高 q 康普顿与低 q 线性）</source>
            <translation>Split by q (Compton at high q, linear at low q)</translation>
        </message>
        <message>
            <source>起点:终点</source>
            <translation>Start:end</translation>
        </message>
        <message>
            <source>应用谱处理</source>
            <translation>Apply spectral processing</translation>
        </message>
        <message>
            <source>线性拟合 / %1</source>
            <translation>Linear fit / %1</translation>
        </message>
        <message>
            <source>面积归一化 / %1</source>
            <translation>Area normalization / %1</translation>
        </message>
        <message>
            <source>低 q 拟合 / %1</source>
            <translation>Low-q fit / %1</translation>
        </message>
        <message>
            <source>扣背底与归一化</source>
            <translation>Background subtraction and normalization</translation>
        </message>
        <message>
            <source>XY 选点与体素谱</source>
            <translation>XY voxel selection and spectrum</translation>
        </message>
        <message>
            <source>沿 X 三维谱图</source>
            <translation>3D spectral plot along X</translation>
        </message>
        <message>
            <source>单能量强度</source>
            <translation>Single-energy intensity</translation>
        </message>
        <message>
            <source>双能量差值 S(Eb) − S(Ea)</source>
            <translation>Two-energy difference S(Eb) − S(Ea)</translation>
        </message>
        <message>
            <source>起始 Z 索引</source>
            <translation>Starting Z index</translation>
        </message>
        <message>
            <source>切片数</source>
            <translation>Number of slices</translation>
        </message>
        <message>
            <source>间隔</source>
            <translation>Spacing</translation>
        </message>
        <message>
            <source>XY 切片组</source>
            <translation>XY slice series</translation>
        </message>
        <message>
            <source>第二等值面</source>
            <translation>Second isosurface</translation>
        </message>
        <message>
            <source>生成等值面</source>
            <translation>Generate isosurface</translation>
        </message>
        <message>
            <source>阈值</source>
            <translation>Threshold</translation>
        </message>
        <message>
            <source>三维等值面</source>
            <translation>3D isosurface</translation>
        </message>
        <message>
            <source>参考谱拟合四联图</source>
            <translation>Four-panel reference-spectrum fit</translation>
        </message>
        <message>
            <source>3 三维体素</source>
            <translation>3 3D Voxels</translation>
        </message>
        <message>
            <source>4 四维体素与瀑布图</source>
            <translation>4 4D Voxels and Spectral Waterfall</translation>
        </message>
        <message>
            <source>取消</source>
            <translation>Cancel</translation>
        </message>
        <message>
            <source>载入已有方案</source>
            <translation>Load existing configuration</translation>
        </message>
        <message>
            <source>保存当前配置</source>
            <translation>Save current configuration</translation>
        </message>
        <message>
            <source>正在取消…</source>
            <translation>Canceling…</translation>
        </message>
        <message>
            <source>%1 %2</source>
            <translation>%1 %2</translation>
        </message>
        <message>
            <source>已载入方案，请核对文件和曝光。</source>
            <translation>Configuration loaded. Check the files and exposure times.</translation>
        </message>
        <message>
            <source>配置已保存到 %1</source>
            <translation>Configuration saved to %1</translation>
        </message>
        <message>
            <source>X 网格步长必须为正数，留空时根据薄膜标定自动选择。</source>
            <translation>X grid spacing must be positive. Leave blank to derive it from the foil calibration.</translation>
        </message>
        <message>
            <source>正在校验扫描、剂量与 ROI…</source>
            <translation>Validating scans, dose, and ROIs…</translation>
        </message>
        <message>
            <source>输入已校验。核对晶体后设置谱处理和 Ea、Eb。</source>
            <translation>Inputs validated. Review the crystals, then set spectral processing and Ea and Eb.</translation>
        </message>
        <message>
            <source>保存四维结果</source>
            <translation>Save 4D result</translation>
        </message>
        <message>
            <source>无法写入结果，请选择尚未使用的文件名。</source>
            <translation>Could not write the result. Choose a filename that is not in use.</translation>
        </message>
        <message>
            <source>诊断 PNG 已存在，请选择新的结果文件名。</source>
            <translation>The diagnostic PNG already exists. Choose a new result filename.</translation>
        </message>
        <message>
            <source>正在校验四维重建输入…</source>
            <translation>Validating 4D reconstruction inputs…</translation>
        </message>
        <message>
            <source>四维结果已保存到 %1</source>
            <translation>4D result saved to %1</translation>
        </message>
        <message>
            <source>请先选择含晶体 q 的逐晶体宽谱。</source>
            <translation>Select a per-crystal wide-range spectrum that includes crystal q values.</translation>
        </message>
        <message>
            <source>请填写低 q 线性拟合区间。</source>
            <translation>Enter the low-q linear fitting range.</translation>
        </message>
        <message>
            <source>差值投影已完成。可在本页检查投影、设置空间参数并反演。</source>
            <translation>Difference projection complete. Review it here, set the spatial parameters, and run the inversion.</translation>
        </message>
        <message>
            <source>正在准备空间反演…</source>
            <translation>Preparing spatial inversion…</translation>
        </message>
        <message>
            <source>三维差值已保存到 %1</source>
            <translation>3D difference saved to %1</translation>
        </message>
        <message>
            <source>已载入四维结果。</source>
            <translation>4D result loaded.</translation>
        </message>
        <message>
            <source>样品帧 %1 · 独立能量点 %2</source>
            <translation>Sample frames: %1 · Distinct energy points: %2</translation>
        </message>
        <message>
            <source>已收敛</source>
            <translation>Converged</translation>
        </message>
        <message>
            <source>未收敛</source>
            <translation>Not converged</translation>
        </message>
        <message>
            <source>D · 分区平均谱与参考谱</source>
            <translation>D · Region-averaged spectra and references</translation>
        </message>
        <message>
            <source>能量转移 (eV)</source>
            <translation>Energy transfer (eV)</translation>
        </message>
        <message>
            <source>入射能量 (keV)</source>
            <translation>Incident energy (keV)</translation>
        </message>
        <message>
            <source>面积归一强度 (1/keV)</source>
            <translation>Area-normalized intensity (1/keV)</translation>
        </message>
        <message>
            <source>扣背底后的相对强度</source>
            <translation>Background-subtracted relative intensity</translation>
        </message>
        <message>
            <source>相对强度</source>
            <translation>Relative intensity</translation>
        </message>
        <message>
            <source>请先填写适用于所选晶体的分析器参考能量。</source>
            <translation>Enter an analyzer reference energy for the selected crystals first.</translation>
        </message>
        <message>
            <source>XY · Z %1 mm · %2%3</source>
            <translation>XY · Z %1 mm · %2%3</translation>
        </message>
        <message>
            <source> · 未收敛</source>
            <translation> · Not converged</translation>
        </message>
        <message>
            <source>重建原始谱</source>
            <translation>Raw reconstructed spectrum</translation>
        </message>
        <message>
            <source>扣除项</source>
            <translation>Subtracted component</translation>
        </message>
        <message>
            <source>X %1 · Y %2 · Z %3 mm    原始谱含未收敛通道，详见重建诊断</source>
            <translation>X %1 · Y %2 · Z %3 mm    The raw spectrum includes unconverged channels. See reconstruction diagnostics.</translation>
        </message>
        <message>
            <source>处理后</source>
            <translation>Processed</translation>
        </message>
        <message>
            <source>原始谱</source>
            <translation>Raw spectrum</translation>
        </message>
        <message>
            <source>体素谱</source>
            <translation>Voxel spectrum</translation>
        </message>
        <message>
            <source>Y %1 mm · Z %2 mm</source>
            <translation>Y %1 mm · Z %2 mm</translation>
        </message>
        <message>
            <source> · %1 条谱线</source>
            <translation> · %1 spectra</translation>
        </message>
        <message>
            <source> · 显示抽样</source>
            <translation> · Display subsampled</translation>
        </message>
        <message>
            <source>请选择两个不同的能量。</source>
            <translation>Select two distinct energies.</translation>
        </message>
        <message>
            <source>双能量衬度 · S(%1) − S(%2) · %3</source>
            <translation>Two-energy contrast · S(%1) − S(%2) · %3</translation>
        </message>
        <message>
            <source>区间积分强度 · %1 至 %2 · %3</source>
            <translation>Energy-interval integral · %1 to %2 · %3</translation>
        </message>
        <message>
            <source>积分面积（无量纲）</source>
            <translation>Integrated area (dimensionless)</translation>
        </message>
        <message>
            <source>单能量 %1 · %2</source>
            <translation>Single energy %1 · %2</translation>
        </message>
        <message>
            <source> · 通道未收敛，仅供诊断</source>
            <translation> · Channel did not converge (diagnostic only)</translation>
        </message>
        <message>
            <source>当前设置下没有有效体素。</source>
            <translation>No valid voxels for the current settings.</translation>
        </message>
        <message>
            <source>%1    ·    %2    ·    有效体素 %3 / %4</source>
            <translation>%1 · %2 · Valid voxels: %3 / %4</translation>
        </message>
        <message>
            <source>    灰色为无效</source>
            <translation>    Gray indicates invalid voxels</translation>
        </message>
        <message>
            <source>基体参考谱</source>
            <translation>Matrix reference spectrum</translation>
        </message>
        <message>
            <source>目标参考谱</source>
            <translation>Target reference spectrum</translation>
        </message>
        <message>
            <source>单条谱，能量转移以 eV 表示</source>
            <translation>Single spectrum with energy transfer in eV</translation>
        </message>
        <message>
            <source>参考谱 (*.h5 *.hdf5 *.tsv *.txt)</source>
            <translation>Reference spectrum (*.h5 *.hdf5 *.tsv *.txt)</translation>
        </message>
        <message>
            <source>自动取共同能区</source>
            <translation>Use the common energy range automatically</translation>
        </message>
        <message>
            <source>Z 索引</source>
            <translation>Z index</translation>
        </message>
        <message>
            <source>分析器能量 / keV</source>
            <translation>Analyzer energy / keV</translation>
        </message>
        <message>
            <source>拟合能区 / eV</source>
            <translation>Fitting range / eV</translation>
        </message>
        <message>
            <source>系数阈值 ±</source>
            <translation>Coefficient threshold ±</translation>
        </message>
        <message>
            <source>拟合当前切片</source>
            <translation>Fit current slice</translation>
        </message>
        <message>
            <source>A · 总强度</source>
            <translation>A · Total intensity</translation>
        </message>
        <message>
            <source>B · 基体拟合残差平方和</source>
            <translation>B · Matrix fit residual sum of squares</translation>
        </message>
        <message>
            <source>C · 目标谱有符号系数</source>
            <translation>C · Signed target-spectrum coefficient</translation>
        </message>
        <message>
            <source>X / mm</source>
            <translation>X / mm</translation>
        </message>
        <message>
            <source>请选择基体和目标的两条参考谱。</source>
            <translation>Select the matrix and target reference spectra.</translation>
        </message>
        <message>
            <source>参考谱拟合使用一段连续能区。</source>
            <translation>Reference-spectrum fitting uses one continuous energy range.</translation>
        </message>
        <message>
            <source>请填写与四维样品谱匹配的分析器能量。</source>
            <translation>Enter the analyzer energy that matches the 4D sample spectrum.</translation>
        </message>
        <message>
            <source>正在拟合当前切片的体素谱…</source>
            <translation>Fitting voxel spectra in the current slice…</translation>
        </message>
        <message>
            <source>每个参考文件必须恰好包含一条强度谱：%1</source>
            <translation>Each reference file must contain exactly one intensity spectrum: %1</translation>
        </message>
        <message>
            <source>切片拟合完成 · %1 个能量通道 · 正系数 %2 · 负系数 %3</source>
            <translation>Slice fit complete · %1 energy channels · Positive coefficients: %2 · Negative coefficients: %3</translation>
        </message>
        <message>
            <source>A · 拟合通道总强度</source>
            <translation>A · Total intensity across fitted channels</translation>
        </message>
        <message>
            <source>C · 目标谱系数（阈值 ±%1）</source>
            <translation>C · Target-spectrum coefficient (threshold ±%1)</translation>
        </message>
        <message>
            <source>%1 · Z %2 mm</source>
            <translation>%1 · Z %2 mm</translation>
        </message>
        <message>
            <source>正系数区（%1）</source>
            <translation>Positive-coefficient region (%1)</translation>
        </message>
        <message>
            <source>负系数区（%1）</source>
            <translation>Negative-coefficient region (%1)</translation>
        </message>
        <message>
            <source>基体参考</source>
            <translation>Matrix reference</translation>
        </message>
        <message>
            <source>目标参考</source>
            <translation>Target reference</translation>
        </message>
        <message>
            <source>能量转移 / eV</source>
            <translation>Energy transfer / eV</translation>
        </message>
        <message>
            <source>归一化强度</source>
            <translation>Normalized intensity</translation>
        </message>
        <message>
            <source>按 q 分流的参考与参数</source>
            <translation>References and settings by q</translation>
        </message>
        <message>
            <source>逐晶体宽谱</source>
            <translation>Per-crystal wide-range spectra</translation>
        </message>
        <message>
            <source>逐晶体谱 (*.h5 *.hdf5 *.txt *.tsv)</source>
            <translation>Per-crystal spectra (*.h5 *.hdf5 *.txt *.tsv)</translation>
        </message>
        <message>
            <source>高 q 最低值 / Å⁻¹</source>
            <translation>Minimum high q / Å⁻¹</translation>
        </message>
        <message>
            <source>HF 壳层表</source>
            <translation>HF shell table</translation>
        </message>
        <message>
            <source>DABAX (*.dat);;所有文件 (*)</source>
            <translation>DABAX (*.dat);;All files (*)</translation>
        </message>
        <message>
            <source>元素及原子计量</source>
            <translation>Elements and stoichiometry</translation>
        </message>
        <message>
            <source>HF 芯谱比例</source>
            <translation>HF core spectrum scale</translation>
        </message>
        <message>
            <source>价电子结合能上限 / eV</source>
            <translation>Maximum valence binding energy / eV</translation>
        </message>
        <message>
            <source>宽谱 HF 归一化</source>
            <translation>HF normalization of wide-range spectra</translation>
        </message>
        <message>
            <source>宽谱芯谱尾部直线</source>
            <translation>Linear core-tail fit for wide-range spectra</translation>
        </message>
        <message>
            <source>宽谱价电子轮廓拟合</source>
            <translation>Valence-profile fit for wide-range spectra</translation>
        </message>
        <message>
            <source>高 q 残余直线</source>
            <translation>High-q residual linear fit</translation>
        </message>
        <message>
            <source>参考幅度匹配</source>
            <translation>Reference amplitude matching</translation>
        </message>
        <message>
            <source> / eV</source>
            <translation> / eV</translation>
        </message>
        <message>
            <source>面积归一化请使用一段连续能区。</source>
            <translation>Use one continuous range for area normalization.</translation>
        </message>
        <message>
            <source>请填写线性背底或面积归一化能区。</source>
            <translation>Enter a linear background fitting range or an area normalization range.</translation>
        </message>
        <message>
            <source>面积归一化</source>
            <translation>Area normalization</translation>
        </message>
        <message>
            <source>线性扣除</source>
            <translation>Linear subtraction</translation>
        </message>
        <message>
            <source>低 q 线性扣除</source>
            <translation>Low-q linear subtraction</translation>
        </message>
        <message>
            <source>旧结果含多个晶体。请重新分箱并选择目标晶体，再应用高 q 康普顿扣除。</source>
            <translation>This legacy result combines several crystals. Bin the source data and select the target crystal before applying high-q Compton subtraction.</translation>
        </message>
        <message>
            <source>高 q 康普顿扣除 · %1</source>
            <translation>High-q Compton subtraction · %1</translation>
        </message>
        <message>
            <source>%1 + 面积归一化</source>
            <translation>%1 + area normalization</translation>
        </message>
        <message>
            <source>%1已应用于四维结果。无有效处理值的位置以灰色显示。</source>
            <translation>Applied %1 to the 4D result. Voxels without valid processed values appear in gray.</translation>
        </message>
        <message>
            <source>正在校验晶体 q、准备参考并处理体素谱…</source>
            <translation>Checking crystal q values, preparing references, and processing voxel spectra…</translation>
        </message>
        <message>
            <source>正在逐体素处理谱…</source>
            <translation>Processing spectra voxel by voxel…</translation>
        </message>
        <message>
            <source>请先选择有有效体素的强度或衬度场。</source>
            <translation>Select an intensity or contrast field with valid voxels.</translation>
        </message>
        <message>
            <source>正在提取三维等值面…</source>
            <translation>Extracting the 3D isosurface…</translation>
        </message>
        <message>
            <source>    /    %1</source>
            <translation>    /    %1</translation>
        </message>
        <message>
            <source>等值面已生成，共 %1 个三角形。</source>
            <translation>Isosurface generated with %1 triangles.</translation>
        </message>
        <message>
            <source>当前阈值没有等值面，请调整阈值。</source>
            <translation>No isosurface at this threshold. Adjust the threshold.</translation>
        </message>
        <message>
            <source>ROI 标定完成。</source>
            <translation>ROI calibration complete.</translation>
        </message>
        <message>
            <source>X %1 · Y %2 · Z %3 mm</source>
            <translation>X %1 · Y %2 · Z %3 mm</translation>
        </message>
        <message>
            <source>两条参考谱均须覆盖拟合能区，且该能区至少有五个已收敛通道。</source>
            <translation>Both reference spectra must cover the fit range, which requires at least five converged channels.</translation>
        </message>
        <message>
            <source>使用同一样品、相同晶体标定且已做 I0 归一化的逐晶体宽谱。</source>
            <translation>Use I0-normalized per-crystal wide spectra from the same sample and crystal calibration.</translation>
        </message>
        <message>
            <source>能量通道 %1</source>
            <translation>Energy channels: %1</translation>
        </message>
        <message>
            <source>输入已校验。</source>
            <translation>Inputs validated.</translation>
        </message>
        <message>
            <source>选择与宽谱共有、避开待分析吸收边的能区。</source>
            <translation>Choose a range shared with the wide spectrum and away from the target absorption edge.</translation>
        </message>
        <message>
            <source>逐能量反投影已完成。</source>
            <translation>Per-energy back projection complete.</translation>
        </message>
        <message>
            <source>阈值 %1%2</source>
            <translation>Threshold %1%2</translation>
        </message>
        <message><source>吸收修正</source><translation>Absorption correction</translation></message>
        <message>
            <source>解析几何</source>
            <translation>Analytic Geometry</translation>
        </message>
        <message>
            <source>几何参考扫描</source>
            <translation>Geometry Reference Scan</translation>
        </message>
        <message>
            <source>参数表</source>
            <translation>Slope Table</translation>
        </message>
        <message>
            <source>几何来源</source>
            <translation>Geometry Source</translation>
        </message>
        <message>
            <source>选择几何参考扫描</source>
            <translation>Select Geometry Reference Scan</translation>
        </message>
        <message>
            <source>与参考比较</source>
            <translation>Compare with Reference</translation>
        </message>
        <message>
            <source>放大率 M</source>
            <translation>Magnification M</translation>
        </message>
        <message>
            <source>分析器到探测器的距离 ÷ 样品到分析器的距离</source>
            <translation>Analyzer-to-detector distance divided by sample-to-analyzer distance</translation>
        </message>
        <message>
            <source>方向角 α / °</source>
            <translation>Trajectory angle α (°)</translation>
        </message>
        <message>
            <source>0° 沿行向下，90° 沿列向右，180° 沿行向上</source>
            <translation>0° down the rows, 90° right along the columns, 180° up the rows</translation>
        </message>
        <message>
            <source>用参考扫描标定 M</source>
            <translation>Fit M from Reference</translation>
        </message>
        <message>
            <source>ROI 计数质心</source>
            <translation>ROI Count Centroid</translation>
        </message>
        <message>
            <source>探测器中心</source>
            <translation>Detector Center</translation>
        </message>
        <message>
            <source>指定像素</source>
            <translation>Specified Pixel</translation>
        </message>
        <message>
            <source>深度锚点</source>
            <translation>Depth Anchor</translation>
        </message>
        <message>
            <source>锚点行 / px</source>
            <translation>Anchor row (px)</translation>
        </message>
        <message>
            <source>锚点列 / px</source>
            <translation>Anchor column (px)</translation>
        </message>
        <message>
            <source>相对深度原点 / mm</source>
            <translation>Relative depth origin (mm)</translation>
        </message>
        <message>
            <source>FWHM / px</source>
            <translation>FWHM (px)</translation>
        </message>
        <message>
            <source>相对深度以锚点为基准，再加上原点偏移。</source>
            <translation>Relative depth is measured from the anchor and shifted by the origin offset.</translation>
        </message>
        <message>
            <source>备用 q / Å⁻¹</source>
            <translation>Fallback q (Å⁻¹)</translation>
        </message>
        <message>
            <source>2θ / °</source>
            <translation>2θ (°)</translation>
        </message>
        <message>
            <source>位移 / px/mm</source>
            <translation>Speed (px/mm)</translation>
        </message>
        <message>
            <source>尺度 / mm/px</source>
            <translation>Scale (mm/px)</translation>
        </message>
        <message>
            <source>来源</source>
            <translation>Source</translation>
        </message>
        <message>
            <source>几何参考扫描（可选）</source>
            <translation>Geometry Reference Scan (Optional)</translation>
        </message>
        <message>
            <source>请输入有效数值（%1）。</source>
            <translation>Enter a valid value for %1.</translation>
        </message>
        <message>
            <source>X 分箱间距</source>
            <translation>X bin spacing</translation>
        </message>
        <message>
            <source>方向角 α</source>
            <translation>Trajectory angle α</translation>
        </message>
        <message>
            <source>混合模式</source>
            <translation>Hybrid mode</translation>
        </message>
        <message>
            <source>检查 M、2θ 和方向角 α 的符号。</source>
            <translation>Check M, 2θ, and the sign of the trajectory angle α.</translation>
        </message>
        <message>
            <source>一致</source>
            <translation>Match</translation>
        </message>
        <message>
            <source>不一致</source>
            <translation>Mismatch</translation>
        </message>
        <message>
            <source>未比对</source>
            <translation>Unavailable</translation>
        </message>
        <message>
            <source>ROI 投影的深度范围超出参考扫描实测范围。</source>
            <translation>The projected ROI extends beyond the measured depth range of the reference scan.</translation>
        </message>
        <message>
            <source>部分晶体的几何与参考扫描不一致。</source>
            <translation>The geometry of some crystals differs from the reference scan.</translation>
        </message>
        <message>
            <source>没有可与参考扫描比对的晶体。</source>
            <translation>No crystals could be compared with the reference scan.</translation>
        </message>
        <message>
            <source>几何警告</source>
            <translation>Geometry Warning</translation>
        </message>
        <message>
            <source>IXS 衬度分析失败</source>
            <translation>IXS Contrast Analysis Failed</translation>
        </message>
        <message>
            <source>FWHM 中位数 %1 mm</source>
            <translation>Median FWHM %1 mm</translation>
        </message>
        <message>
            <source>分辨率：未知（未提供 fwhm_px）</source>
            <translation>Resolution unknown (fwhm_px not supplied)</translation>
        </message>
        <message>
            <source>X 分箱间距 %1 mm · %2</source>
            <translation>X bin spacing %1 mm · %2</translation>
        </message>
        <message>
            <source> · 几何来源 %1</source>
            <translation> · Geometry %1</translation>
        </message>
        <message>
            <source> · 混合模式</source>
            <translation> · Hybrid mode</translation>
        </message>
        <message>
            <source> · M %1 · α %2°</source>
            <translation> · M %1 · α %2°</translation>
        </message>
        <message>
            <source> · 锚点 %1 · 原点 %2 mm</source>
            <translation> · Anchor %1 · Origin %2 mm</translation>
        </message>
        <message>
            <source>FWHM %1 mm</source>
            <translation>FWHM %1 mm</translation>
        </message>
        <message>
            <source>legacy · 旧格式（联合反演）</source>
            <translation>legacy · Joint reconstruction</translation>
        </message>
        <message>
            <source>相对深度 (mm)</source>
            <translation>Relative depth (mm)</translation>
        </message>
        <message>
            <source>%1 %2 · Y %3 · Z %4 mm · 原始谱含未收敛通道</source>
            <translation>%1 %2 · Y %3 · Z %4 mm · Raw spectrum includes unconverged channels</translation>
        </message>
        <message>
            <source>%1 %2 · Y %3 · Z %4 mm</source>
            <translation>%1 %2 · Y %3 · Z %4 mm</translation>
        </message>
        <message><source>可用内存不足，计算已停止。</source><translation>Calculation stopped because there is not enough available memory.</translation></message>
        <message><source>可用内存不足，无法显示晶体预览。</source><translation>There is not enough available memory to display the crystal preview.</translation></message>
        <message><source>内存警告</source><translation>Memory Warning</translation></message>
        <message><source>预计峰值内存约 %1 GiB。可用内存不足时，分箱可能失败。</source><translation>Estimated peak memory is %1 GiB. Binning may fail if available memory is insufficient.</translation></message>
        <message><source>继续分箱</source><translation>Continue Binning</translation></message>
        <message><source>返回</source><translation>Back</translation></message>
        <message><source>结果 %1 · 预计峰值 %2</source><translation>Result %1 · Estimated peak %2</translation></message>
        <message><source>X 起点 / mm</source><translation>X start (mm)</translation></message>
        <message><source>X 终点 / mm</source><translation>X end (mm)</translation></message>
        <message><source>X 范围 / mm</source><translation>X range (mm)</translation></message>
        <message><source>全范围</source><translation>Full Range</translation></message>
        <message><source>所选 X 范围内没有分箱层。</source><translation>There are no bin layers in the selected X range.</translation></message>
        <message><source> · %1 / %2 层</source><translation> · %1 / %2 layers</translation></message>
        <message><source> · 能量抽样</source><translation> · Energy sampled</translation></message>
        <message><source>晶体间隔 / °</source><translation>Crystal pitch (°)</translation></message>
        <message><source>从样品读取</source><translation>Read from Sample</translation></message>
        <message><source>散射几何</source><translation>Scattering Geometry</translation></message>
        <message><source>平均 q / Å⁻¹</source><translation>Mean q (Å⁻¹)</translation></message>
        <message><source>校验并标定</source><translation>Validate and Calibrate</translation></message>
        <message><source>自动</source><translation>Auto</translation></message>
        <message><source>薄膜曝光 / s</source><translation>Foil exposure (s)</translation></message>
        <message><source>薄膜厚度 / mm</source><translation>Foil thickness (mm)</translation></message>
        <message><source>参数表须包含逐晶体的行、列位移斜率。</source><translation>The table must include row and column displacement slopes for each crystal.</translation></message>
        <message><source>选择晶体几何 TSV</source><translation>Select Crystal Geometry TSV</translation></message>
        <message><source>深度原点</source><translation>Depth origin</translation></message>
        <message><source>显示偏移 / mm</source><translation>Display offset (mm)</translation></message>
        <message><source>只平移显示坐标，不改变分箱边界。</source><translation>Shifts the displayed coordinates while keeping bin boundaries fixed.</translation></message>
        <message><source>能量零点（必填）</source><translation>Energy Zero (Required)</translation></message>
        <message><source>优先使用通过拟合的弹性峰。没有合格峰时，依次使用晶体几何 TSV 中的 analyzer_kev 和备用值。</source><translation>Accepted elastic peak fits take priority. If a fit is unavailable or rejected, XRI uses analyzer_kev from the crystal geometry TSV, then the fallback value.</translation></message>
        <message><source>选择弹性峰扫描</source><translation>Select Elastic Scan</translation></message>
        <message><source>参考扫描校验</source><translation>Reference Scan Check</translation></message>
        <message><source>不校验</source><translation>Skip check</translation></message>
        <message><source>只比对</source><translation>Compare only</translation></message>
        <message><source>比对并标定 M</source><translation>Compare and fit M</translation></message>
        <message><source>用途</source><translation>Use</translation></message>
        <message><source>分析器斑点宽度；缺省时结果中的分辨率显示为未知。</source><translation>Analyzer spot width. If left blank, the results show the resolution as unknown.</translation></message>
        <message><source>模组</source><translation>Module</translation></message>
        <message><source>读回 / °</source><translation>Readback (°)</translation></message>
        <message><source>覆盖 / °</source><translation>Override (°)</translation></message>
        <message><source>留空 = 用读回值</source><translation>Blank uses readback</translation></message>
        <message><source>尚未标定。</source><translation>Calibration pending.</translation></message>
        <message><source>I0 标定</source><translation>I0 Calibration</translation></message>
        <message><source>样品分箱使用 I0 归一</source><translation>Normalize sample counts by I0 during binning</translation></message>
        <message><source>零点 / keV</source><translation>Energy zero (keV)</translation></message>
        <message><source>q / Å⁻¹</source><translation>q (Å⁻¹)</translation></message>
        <message><source>分辨率 / mm</source><translation>Resolution (mm)</translation></message>
        <message><source>校验</source><translation>Check</translation></message>
        <message><source>零点来源</source><translation>Zero source</translation></message>
        <message><source>峰位 / keV</source><translation>Peak position (keV)</translation></message>
        <message><source>拟合</source><translation>Fit</translation></message>
        <message><source>FWHM / eV</source><translation>FWHM (eV)</translation></message>
        <message><source>弹性峰拟合</source><translation>Elastic Peak Fit</translation></message>
        <message><source>I0 监测</source><translation>I0 Monitor</translation></message>
        <message><source>输入校验</source><translation>Input Validation</translation></message>
        <message><source>几何参考扫描（必填）</source><translation>Geometry Reference Scan (Required)</translation></message>
        <message><source>解析几何比对</source><translation>Analytic Geometry Comparison</translation></message>
        <message><source>请设置能量零点。选择弹性峰扫描、提供含能量的晶体几何 TSV，或填写备用分析器能量。</source><translation>Set the energy zero. Select an elastic scan, provide a crystal geometry TSV with analyzer energies, or enter a fallback analyzer energy.</translation></message>
        <message><source>标定 M 需要选择几何参考扫描。</source><translation>Select a geometry reference scan to fit M.</translation></message>
        <message><source>请先在第 1 步校验数据并完成标定。</source><translation>Validate the data and complete calibration in Step 1 first.</translation></message>
        <message><source>请至少采用一个具有有效能量零点的晶体。</source><translation>Select at least one crystal with a valid energy zero.</translation></message>
        <message><source>分析器能量</source><translation>Analyzer energy</translation></message>
        <message><source>正在校验扫描、标定晶体几何与能量零点…</source><translation>Validating scans and calibrating crystal geometry and energy zeros…</translation></message>
        <message><source>标定完成。请核对能量零点、I0 和采用的晶体。</source><translation>Calibration complete. Check the energy zeros, I0, and selected crystals.</translation></message>
        <message><source>从样品文件读取</source><translation>Read from the sample file</translation></message>
        <message><source>样品文件没有该模组的读回值，请填写覆盖值</source><translation>The sample file has no readback for this module. Enter an override.</translation></message>
        <message><source>能量零点：未标定</source><translation>Energy zero uncalibrated</translation></message>
        <message><source>弹性峰</source><translation>Elastic peak</translation></message>
        <message><source>备用值</source><translation>Fallback</translation></message>
        <message><source>缺失</source><translation>Missing</translation></message>
        <message><source>未拟合</source><translation>No fit</translation></message>
        <message><source>通过</source><translation>Accepted</translation></message>
        <message><source>未通过</source><translation>Rejected</translation></message>
        <message><source>尺度 %1 mm/px</source><translation>Scale %1 mm/px</translation></message>
        <message><source>缺少有效能量零点，不能参与分箱。</source><translation>Binning requires a valid energy zero.</translation></message>
        <message><source>轨迹 RMS %1 像素</source><translation>Track RMS %1 pixels</translation></message>
        <message><source>参考扫描截距</source><translation>Reference scan intercept</translation></message>
        <message><source>x 语义：绝对（参考扫描）</source><translation>Absolute x (reference scan)</translation></message>
        <message><source>x 语义：相对（锚点 %1）</source><translation>Relative x (anchor %1)</translation></message>
        <message><source>标尺 %1 px/mm / %2 mm/px · 分辨率 %3</source><translation>Scale %1 px/mm (%2 mm/px) · Resolution %3</translation></message>
        <message><source>%1 mm</source><translation>%1 mm</translation></message>
        <message><source>未知（未提供 fwhm_px）</source><translation>unknown (missing fwhm_px)</translation></message>
        <message><source>标尺：不可用</source><translation>Scale unavailable</translation></message>
        <message><source>⚠ ROI 投影的深度范围超出参考扫描实测范围。</source><translation>⚠ The projected ROI extends beyond the measured depth range of the reference scan.</translation></message>
        <message><source>⚠ 部分晶体的几何与参考扫描不一致。</source><translation>⚠ The geometry of some crystals differs from the reference scan. </translation></message>
        <message><source>⚠ 参考比对没有可比对的晶体。</source><translation>⚠ No crystals are available for comparison with the reference scan. </translation></message>
        <message><source>混合模式 M=%1</source><translation>Hybrid mode M=%1</translation></message>
        <message><source>解析几何 M=%1 α=%2°</source><translation>Analytic geometry M=%1 α=%2°</translation></message>
        <message><source>几何来源：%1</source><translation>Geometry source · %1</translation></message>
        <message><source>有效能量零点 %1 / %2</source><translation>Valid energy zeros %1 / %2</translation></message>
        <message><source>&#10;弹性峰拟合通过 %1 / %2</source><translation>&#10;Accepted elastic peak fits %1 / %2</translation></message>
        <message><source>&#10;已排除 %1 个缺少零点的晶体。</source><translation>&#10;Crystals excluded for missing energy zeros · %1</translation></message>
        <message><source>校验：未进行</source><translation>Check skipped</translation></message>
        <message><source>校验：%1 · %2 晶体 · 比值 %3–%4 · %5</source><translation>Check · %1 · %2 crystals · Ratio %3–%4 · %5</translation></message>
        <message><source>符号一致</source><translation>Signs match</translation></message>
        <message><source>符号不一致</source><translation>Signs differ</translation></message>
        <message><source>采用零点 %1 keV（%2）</source><translation>Energy zero %1 keV (%2)</translation></message>
        <message><source>拟合通过</source><translation>Fit accepted</translation></message>
        <message><source>拟合未通过 · %1</source><translation>Fit rejected · %1</translation></message>
        <message><source>实测</source><translation>Measured</translation></message>
        <message><source>拟合峰位</source><translation>Fitted peak position</translation></message>
        <message><source>%1 · 弹性峰</source><translation>%1 · Elastic peak</translation></message>
        <message><source>计数 / I0</source><translation>Counts / I0</translation></message>
        <message><source>样品 I0</source><translation>Sample I0</translation></message>
        <message><source>样品逐帧 I0</source><translation>Sample I0 by Frame</translation></message>
        <message><source>帧号</source><translation>Frame number</translation></message>
        <message><source>样品 I0 %1</source><translation>Sample I0 %1</translation></message>
        <message><source>中位数 I0_ref = %1</source><translation>Median I0_ref = %1</translation></message>
        <message><source>弹性扫描 I0</source><translation>Elastic scan I0</translation></message>
        <message><source>弹性扫描 I0 %1</source><translation>Elastic scan I0 %1</translation></message>
        <message><source>弹性峰已按逐帧 I0 归一。</source><translation>Elastic peak counts are normalized by I0 for each frame.</translation></message>
        <message><source>弹性扫描无 I0 通道，按原始计数拟合。</source><translation>The elastic scan has no I0 channel. The fit uses raw counts.</translation></message>
        <message><source>nx=%1 · 覆盖 %2…%3 mm · 结果 %4 · 预计峰值 %5</source><translation>nx=%1 · Range %2 to %3 mm · Result %4 · Estimated peak %5</translation></message>
        <message><source>分辨率 %1 mm</source><translation>Resolution %1 mm</translation></message>
        <message><source>分辨率未知（未提供 fwhm_px）</source><translation>Resolution unknown (missing fwhm_px)</translation></message>
        <message><source>采用 %1/%2 · 中位 %3 mm/px · %4</source><translation>Selected %1/%2 · Median %3 mm/px · %4</translation></message>
        <message><source>Y (mm)</source><translation>Y (mm)</translation></message>
        <message><source>X (mm)</source><translation>X (mm)</translation></message>
        <message>
            <source>数据与 ROI</source>
            <translation>Data + ROI</translation>
        </message>
        <message>
            <source>标定</source>
            <translation>Calibration</translation>
        </message>
        <message>
            <source>晶体分箱</source>
            <translation>Binning</translation>
        </message>
        <message>
            <source>三维结果</source>
            <translation>3D results</translation>
        </message>
    </context>
    <context>
        <name>ComptonProcessing</name>
        <message>
            <source>能损超出 DABAX 轮廓范围。</source>
            <translation>Energy loss is outside the DABAX profile range.</translation>
        </message>
        <message>
            <source>保护能区</source>
            <translation>Protected energy ranges</translation>
        </message>
        <message>
            <source>背景拟合能区</source>
            <translation>background fit ranges</translation>
        </message>
        <message>
            <source>保护能区覆盖了全部拟合区间。</source>
            <translation>The protected ranges cover all fit ranges.</translation>
        </message>
        <message>
            <source>非对称修正的宽度须为有限正数。</source>
            <translation>Asymmetry widths must be finite and positive.</translation>
        </message>
        <message>
            <source>请选择要扣除的 HF 背景壳层。</source>
            <translation>Select the HF background shells to subtract.</translation>
        </message>
        <message>
            <source>HF 表或样品组分中没有壳层 %1。</source>
            <translation>Shell %1 is absent from the HF table or the sample composition.</translation>
        </message>
        <message>
            <source>背景模型未覆盖全部实测能量点。</source>
            <translation>The background model does not cover all measured energies.</translation>
        </message>
        <message>
            <source>拟合能区至少需要两个可约束该背景的实测点。</source>
            <translation>Select at least two measured samples with nonzero background response.</translation>
        </message>
        <message>
            <source>非对称修正的拟合能区须覆盖 pz = 0 两侧。</source>
            <translation>The asymmetry fit needs data on both sides of pz = 0.</translation>
        </message>
        <message>
            <source>背景拟合比例无效。</source>
            <translation>Invalid background fit scale.</translation>
        </message>
        <message>
            <source>宽谱和目标谱的强度单位不一致。</source>
            <translation>The wide-range and target spectra have different intensity units.</translation>
        </message>
        <message>
            <source>目标谱缺少同名晶体的宽谱覆盖。</source>
            <translation>The wide-range spectrum has no coverage for this crystal over the target energies.</translation>
        </message>
        <message>
            <source>已取消谱学分析。</source>
            <translation>Spectral analysis canceled.</translation>
        </message>
        <message>
            <source>请填写%1。</source>
            <translation>Enter %1.</translation>
        </message>
        <message>
            <source>%1的起止值无效。</source>
            <translation>Invalid bounds for %1.</translation>
        </message>
        <message>
            <source>缺少有效的分析器能量或散射角。</source>
            <translation>A valid analyzer energy or scattering angle is missing.</translation>
        </message>
        <message>
            <source>HF 壳层动量网格无效。</source>
            <translation>Invalid HF shell momentum grid.</translation>
        </message>
        <message>
            <source>HF 壳层动量网格须递增。</source>
            <translation>The HF shell momentum grid must be increasing.</translation>
        </message>
        <message>
            <source>组分格式示例 Li:1, Ni:0.9, Co:0.05, Mn:0.05, O:2。</source>
            <translation>Example composition: Li:1, Ni:0.9, Co:0.05, Mn:0.05, O:2.</translation>
        </message>
        <message>
            <source>请填写样品元素与原子计量数。</source>
            <translation>Enter the sample elements and stoichiometric coefficients.</translation>
        </message>
        <message>
            <source>请选择可读取的 DABAX ComptonProfiles.dat。</source>
            <translation>Select a readable DABAX ComptonProfiles.dat file.</translation>
        </message>
        <message>
            <source>HF 表缺少 %1 的壳层数据。</source>
            <translation>The HF table is missing shell data for %1.</translation>
        </message>
        <message>
            <source>HF 壳层占据数无效。</source>
            <translation>Invalid HF shell occupation number.</translation>
        </message>
        <message>
            <source>HF 壳层结合能列数无效。</source>
            <translation>Invalid number of HF shell binding-energy columns.</translation>
        </message>
        <message>
            <source>HF 壳层结合能无效。</source>
            <translation>Invalid HF shell binding energy.</translation>
        </message>
        <message>
            <source>HF 壳层强度列数无效。</source>
            <translation>Invalid number of HF shell intensity columns.</translation>
        </message>
        <message>
            <source>HF 动量数据无效。</source>
            <translation>Invalid HF momentum data.</translation>
        </message>
        <message>
            <source>HF 壳层强度无效。</source>
            <translation>Invalid HF shell intensity.</translation>
        </message>
        <message>
            <source>HF 表缺少元素 %1。</source>
            <translation>The HF table is missing element %1.</translation>
        </message>
        <message>
            <source>分析器几何超出 HF 动量反算范围。</source>
            <translation>The analyzer geometry is outside the range of the HF momentum inversion.</translation>
        </message>
        <message>
            <source>入射能量无效。</source>
            <translation>Invalid incident energy.</translation>
        </message>
        <message>
            <source>康普顿截面修正无效。</source>
            <translation>Invalid Compton cross-section correction.</translation>
        </message>
        <message>
            <source>宽谱归一化区间缺少正的实验或 HF 面积。</source>
            <translation>The wide-range normalization interval must have positive experimental and HF integrals.</translation>
        </message>
        <message>
            <source>HF 归一化系数无效。</source>
            <translation>Invalid HF normalization factor.</translation>
        </message>
        <message>
            <source>该晶体的电子动量轴不单调。</source>
            <translation>The electron momentum axis is not monotonic for this crystal.</translation>
        </message>
        <message>
            <source>HF 归一化区间</source>
            <translation>HF normalization range</translation>
        </message>
        <message>
            <source>HF 归一化使用一个连续区间。</source>
            <translation>HF normalization requires one continuous range.</translation>
        </message>
        <message>
            <source>HF 芯谱尾部区间</source>
            <translation>HF core-spectrum tail range</translation>
        </message>
        <message>
            <source>价电子轮廓拟合区间</source>
            <translation>Valence-profile fitting range</translation>
        </message>
        <message>
            <source>HF 芯谱比例或价电子截止能量无效。</source>
            <translation>Invalid HF core spectrum scale or valence cutoff energy.</translation>
        </message>
        <message>
            <source>没有可用于提取价电子轮廓的高 q 宽谱。</source>
            <translation>No high-q wide-range spectrum is available for extracting the valence profile.</translation>
        </message>
        <message>
            <source>请先选择逐晶体谱。</source>
            <translation>Select per-crystal spectra first.</translation>
        </message>
        <message>
            <source>线性拟合区间</source>
            <translation>Linear fitting range</translation>
        </message>
        <message>
            <source>请载入宽谱并填写有效的高 q 阈值。</source>
            <translation>Load wide-range spectra and enter a valid high-q threshold.</translation>
        </message>
        <message>
            <source>缺少唯一、有效的晶体 q 值。</source>
            <translation>A unique, valid q value is missing for this crystal.</translation>
        </message>
        <message>
            <source>低 q 线性区间</source>
            <translation>Low-q linear range</translation>
        </message>
        <message>
            <source>高 q 残余直线区间</source>
            <translation>High-q residual linear range</translation>
        </message>
        <message>
            <source>晶体 %1 的宽谱不可用。%2</source>
            <translation>The wide-range spectrum for crystal %1 is unavailable. %2</translation>
        </message>
        <message>
            <source>重建通道的入射能量无效。</source>
            <translation>Invalid incident energy for a reconstruction channel.</translation>
        </message>
        <message>
            <source>重建通道的康普顿截面修正无效。</source>
            <translation>Invalid Compton cross-section correction for a reconstruction channel.</translation>
        </message>
        <message>
            <source>晶体 %1 缺少同名实测谱或能量轴不匹配。</source>
            <translation>Crystal %1 has no matching measured spectrum or its energy axis does not match.</translation>
        </message>
        <message>
            <source>晶体 %1 的能量轴或强度无效。</source>
            <translation>Invalid energy axis or intensity for crystal %1.</translation>
        </message>
        <message>
            <source>洁净区内可配对的 ±pz 实测点不足。请扩大参考能区，确保覆盖康普顿峰两侧。</source>
            <translation>Too few measured ±pz pairs in the clean ranges. Extend the reference range to cover both sides of the Compton peak.</translation>
        </message>
        <message>
            <source>有效配对点不能约束奇函数。请检查参考洁净区和奇函数宽度。</source>
            <translation>The valid pairs do not constrain the odd component. Check the clean reference ranges and both width parameters.</translation>
        </message>
        <message>
            <source>参考洁净区</source>
            <translation>Clean reference ranges</translation>
        </message>
        <message>
            <source>请选择参考晶体并确认宽谱强度单位。</source>
            <translation>Select reference crystals and check the intensity unit of the wide-range spectrum.</translation>
        </message>
        <message>
            <source>请检查单一 HF 归一化区间、芯谱比例和价电子截止能。</source>
            <translation>Specify one HF normalization range and check the core scale and valence cutoff energy.</translation>
        </message>
        <message>
            <source>平滑宽度须非负，奇函数两个宽度须为有限正数。</source>
            <translation>The smoothing width must be nonnegative. Both widths of the odd component must be finite and positive.</translation>
        </message>
        <message>
            <source>重复选择了参考晶体 %1。</source>
            <translation>Reference crystal %1 was selected more than once.</translation>
        </message>
        <message>
            <source>参考晶体 %1 的宽谱未覆盖 pz = 0 两侧。</source>
            <translation>The wide-range scan of reference crystal %1 does not cover both sides of pz = 0.</translation>
        </message>
        <message>
            <source>第 6 步价电子参考轮廓缺失或无效。</source>
            <translation>The valence reference profile from step 6 is missing or invalid.</translation>
        </message>
        <message>
            <source>宽谱来源或参考参数已改变，请重新构建价电子轮廓。</source>
            <translation>The wide-range source or reference settings have changed. Rebuild the valence profile.</translation>
        </message>
        <message>
            <source>晶体 %1 的宽谱与目标谱分析器能量或散射角不匹配。</source>
            <translation>The analyzer energy or scattering angle differs between the wide-range and target scans of crystal %1.</translation>
        </message>
        <message>
            <source>晶体 %1 的目标谱与同名宽谱、实测参考动量区间没有共同覆盖。</source>
            <translation>The target and wide-range scans of crystal %1 have no common coverage within the measured reference momentum range.</translation>
        </message>
        <message>
            <source>参考晶体 %1 的洁净区在 pz = 0 每侧至少需两个实测点，请调整拟合窗口。</source>
            <translation>Adjust the fit windows for reference crystal %1. The clean ranges need at least two measured points on each side of pz = 0.</translation>
        </message>
        <message>
            <source>请指定一个连续的 HF 归一化区间。</source>
            <translation>Specify a single continuous HF normalization range.</translation>
        </message>
        <message>
            <source>宽谱未完整覆盖 HF 归一化区间，禁止外推。</source>
            <translation>The wide-range scan must span the entire HF normalization range. Extrapolation is disabled.</translation>
        </message>
        <message>
            <source>HF 归一化区间内有缺失的实测点或模型点。</source>
            <translation>Measured or modeled values are missing within the HF normalization range.</translation>
        </message>
    </context>
    <context>
        <name>CrystalRoi</name>
        <message>
            <source>缺少或重复的文本 ROI 列 %1。</source>
            <translation>Missing or duplicate text ROI column %1.</translation>
        </message>
        <message>
            <source>文本 ROI 列数与表头不一致。</source>
            <translation>The number of text ROI fields does not match the header.</translation>
        </message>
        <message>
            <source>文本 ROI 列 %1 须为有效整数。</source>
            <translation>Text ROI column %1 must contain a valid integer.</translation>
        </message>
        <message>
            <source>文本 ROI 原始矩形无效。</source>
            <translation>The source ROI rectangle is invalid.</translation>
        </message>
        <message>
            <source>文本 ROI 的 add 值无效。</source>
            <translation>The text ROI add flag is invalid.</translation>
        </message>
        <message>
            <source>文本 ROI 没有数据行。</source>
            <translation>The text ROI table has no data rows.</translation>
        </message>
        <message>
            <source>请选择文本 ROI，并提供两台探测器的尺寸。</source>
            <translation>Select text ROI tables and provide the sizes of both detectors.</translation>
        </message>
        <message>
            <source>ROI 方案须包含 LAMBDA 和 MINIPIX 的有效探测器尺寸。</source>
            <translation>The ROI scheme must contain valid detector sizes for LAMBDA and MINIPIX.</translation>
        </message>
        <message>
            <source>方案中没有可导出的有效 ROI。</source>
            <translation>The ROI scheme has no valid ROIs to export.</translation>
        </message>
        <message>
            <source>%1 · 按旧成像映射将编号 35 的 VU-C3 修正为 VU-A3。</source>
            <translation>%1 · Applied the legacy imaging mapping VU-A3 to row 35 (listed as VU-C3).</translation>
        </message>
        <message>
            <source>%1 · 无法识别晶体 %2。</source>
            <translation>%1 · Unknown crystal %2.</translation>
        </message>
        <message>
            <source>%1 · 晶体 %2 有多个非空 ROI，请先核对编号。</source>
            <translation>%1 · Crystal %2 has several nonempty ROIs. Verify the crystal assignments first.</translation>
        </message>
        <message>
            <source>%1 · 晶体 %2 的 ROI 无可用探测器范围。</source>
            <translation>%1 · The ROI for crystal %2 has no valid detector bounds.</translation>
        </message>
        <message>
            <source>%1 · %2 的矩形上限从 (%3, %4) 截为 (%5, %6)。</source>
            <translation>%1 · Clipped the upper rectangle bounds of %2 from (%3, %4) to (%5, %6).</translation>
        </message>
        <message>
            <source>文本 ROI 中没有可用晶体。</source>
            <translation>The text ROI tables have no usable crystals.</translation>
        </message>
        <message>
            <source>不是支持的 XRI ROI 方案。</source>
            <translation>This is not a supported XRI ROI scheme.</translation>
        </message>
        <message>
            <source>探测器尺寸与当前文件不一致。</source>
            <translation>Detector dimensions do not match the current file.</translation>
        </message>
        <message>
            <source>方案必须包含 75 个晶体。</source>
            <translation>The scheme must contain 75 crystals.</translation>
        </message>
        <message>
            <source>晶体编号或探测器对应关系错误。</source>
            <translation>Incorrect crystal ID or detector assignment.</translation>
        </message>
        <message>
            <source>ROI 状态无效。</source>
            <translation>Invalid ROI state.</translation>
        </message>
        <message>
            <source>ROI 坐标必须为非负整数。</source>
            <translation>ROI coordinates must be nonnegative integers.</translation>
        </message>
        <message>
            <source>空 ROI 必须使用全零坐标。</source>
            <translation>All coordinates of an empty ROI must be zero.</translation>
        </message>
        <message>
            <source>ROI 坐标超出探测器范围或为空。</source>
            <translation>The ROI is empty or outside the detector.</translation>
        </message>
        <message>
            <source>有效晶体必须具有非空 ROI。</source>
            <translation>An enabled crystal must have a nonempty ROI.</translation>
        </message>
        <message>
            <source>晶体 %1 的掩膜编码或边界无效。</source>
            <translation>Invalid mask encoding or bounds for crystal %1.</translation>
        </message>
        <message>
            <source>%1 将完全移出探测器，整组未移动。</source>
            <translation>%1 would leave the detector. The module has not moved.</translation>
        </message>
        <message>
            <source>%1 将越界，整组未移动。可减小步长或勾选“允许裁边”。</source>
            <translation>%1 would cross the edge. Use a smaller step or enable clipping.</translation>
        </message>
        <message>
            <source>本模组还没有 ROI。可先选中本组并采用参考位置。</source>
            <translation>This module has no ROIs. Select the module and apply its reference positions first.</translation>
        </message>
    </context>
    <context>
        <name>Imaging</name>
        <message><source>能量带模式或能量输入方式无效。</source><translation>Invalid integration mode or energy input.</translation></message>
        <message><source>单能量模式需要正且有限的入射能量。</source><translation>Single-energy mode requires a positive, finite incident energy.</translation></message>
        <message><source>单一能量损失需要正且有限的能量损失和分析器能量。</source><translation>Enter a positive, finite energy loss and analyzer energy.</translation></message>
        <message><source>区间模式至少需要一个能量区间。</source><translation>Window mode requires at least one energy window.</translation></message>
        <message><source>能量区间需要两个正且有限的端点，且下限小于上限。</source><translation>Each window needs positive, finite, ascending endpoints.</translation></message>
        <message><source>能量区间不得重叠或共享端点。</source><translation>Energy windows cannot overlap or share endpoints.</translation></message>
        <message><source>单能量和区间模式需要原始薄膜扫描。</source><translation>Single-energy and window modes require the raw foil scan.</translation></message>
        <message><source>目标入射能量对应多个实测点。</source><translation>The target incident energy matches multiple measured points.</translation></message>
        <message><source>单一能量损失对应的入射能量不在实测样品能量点上：请检查能量校准或改选区间模式</source><translation>The target incident energy does not match a measured sample energy. Check the calibration or select window mode.</translation></message>
        <message><source>每个能量区间至少需要两个不同的实测样品能量点。</source><translation>Each window requires two distinct measured sample energies.</translation></message>
        <message><source>所选样品能量超出薄膜实测能区，无法外推空间响应。</source><translation>The selected sample energies exceed the measured foil range.</translation></message>
        <message>
            <source>输入文件已变化，请返回「数据与 ROI」重新校验。</source>
            <translation>An input file changed. Return to Data and ROI and validate the inputs again.</translation>
        </message>
        <message>
            <source>空间标定完成</source>
            <translation>Spatial calibration complete</translation>
        </message>
        <message>
            <source>准备逐能量反投影</source>
            <translation>Preparing per-energy back-projections</translation>
        </message>
        <message>
            <source>逐能量反投影完成</source>
            <translation>Per-energy back-projections complete</translation>
        </message>
        <message>
            <source>开始四维体素求解</source>
            <translation>Starting the 4D voxel solve</translation>
        </message>
        <message>
            <source>比较光斑模型 %1/%2 · %3</source>
            <translation>Comparing spot models %1/%2 · %3</translation>
        </message>
        <message>
            <source>薄箔留出验证 %1/%2 · X = %3 mm</source>
            <translation>Held-out foil %1/%2 · X = %3 mm</translation>
        </message>
        <message>
            <source>找不到输入文件：%1</source>
            <translation>Input file not found: %1</translation>
        </message>
        <message>
            <source>薄膜像素提取 %1 / %2</source>
            <translation>Extracting foil pixels %1 / %2</translation>
        </message>
        <message>
            <source>样品积分 %1 / %2</source>
            <translation>Integrating sample counts %1 / %2</translation>
        </message>
        <message>
            <source>四维体素超过 1600 万。请增大 X 步长或减少扫描范围。</source>
            <translation>The 4D volume exceeds 16 million voxels. Increase the X step or reduce the scan range.</translation>
        </message>
        <message>
            <source>无法写入 Avizo 文件 %1。%2</source>
            <translation>Could not write Avizo file %1. %2</translation>
        </message>
        <message>
            <source>无法保存 Avizo 文件 %1。%2</source>
            <translation>Could not save Avizo file %1. %2</translation>
        </message>
        <message>
            <source>校验扫描与 ROI</source>
            <translation>Validating scans and ROIs</translation>
        </message>
        <message>
            <source>计算期间输入文件已变化，请重新校验后计算差值投影。</source>
            <translation>An input file changed during processing. Validate the inputs and calculate the projection again.</translation>
        </message>
        <message>
            <source>增益锚点必须是差值投影中纳入的晶体。</source>
            <translation>The gain anchor must be a crystal included in the difference projection.</translation>
        </message>
        <message>
            <source>准备薄膜空间标定</source>
            <translation>Preparing foil spatial calibration</translation>
        </message>
        <message>
            <source>1/6 准备薄膜空间标定</source>
            <translation>1/6 Preparing foil spatial calibration</translation>
        </message>
        <message>
            <source>3/6 准备晶体光斑模型和质心轨迹</source>
            <translation>3/6 Preparing crystal spot models and centroid trajectories</translation>
        </message>
        <message>
            <source>已载入薄膜标定缓存，复用光斑响应和空间模型。</source>
            <translation>Loaded the foil calibration from cache and reused its spot responses and spatial models.</translation>
        </message>
        <message>
            <source>已载入预计算薄膜标定。</source>
            <translation>Loaded the precomputed foil calibration.</translation>
        </message>
        <message>
            <source>输入文件自投影计算后已变化，请返回数据与 ROI 重新校验并计算投影。</source>
            <translation>An input file has changed since projection. Return to Data and ROI to validate and calculate the projection again.</translation>
        </message>
        <message>
            <source>校验样品、薄膜、扫描坐标和 ROI</source>
            <translation>Validating sample, foil, scan coordinates, and ROIs</translation>
        </message>
        <message>
            <source>四维反投影缓冲区过大，请缩小 ROI 或减少重复帧。</source>
            <translation>The 4D backprojection buffer is too large. Use smaller ROIs or fewer repeated frames.</translation>
        </message>
        <message>
            <source>按能量累积反投影 %1 / %2</source>
            <translation>Accumulating backprojection by energy %1 / %2</translation>
        </message>
        <message>
            <source>独立求解能量通道 %1 / %2</source>
            <translation>Solving energy channel %1 / %2 independently</translation>
        </message>
        <message>
            <source>四维求解完成</source>
            <translation>4D solve complete</translation>
        </message>
        <message>
            <source>校验扫描计划、坐标、I0 与 ROI</source>
            <translation>Validating the scan plan, coordinates, I0, and ROIs</translation>
        </message>
        <message>
            <source>正在保存 Avizo 体数据 reconstruction.am</source>
            <translation>Saving Avizo volume reconstruction.am</translation>
        </message>
        <message>
            <source>正在用独立薄膜比较目标能区的空间响应…</source>
            <translation>Comparing the spatial response in the target band using an independent foil scan…</translation>
        </message>
        <message>
            <source>目标能区的空间响应待独立薄膜验证。</source>
            <translation>Spatial response in the target band needs verification with an independent foil scan.</translation>
        </message>
        <message>
            <source>空间响应对照已保存。可比较的 ROI 数为 %1。</source>
            <translation>Spatial response comparison saved. %1 ROIs could be compared.</translation>
        </message>
        <message><source>无法打开吸收系数表：%1</source><translation>Cannot open attenuation table: %1</translation></message>
        <message><source>吸收系数表第 %1 行无效，能量须严格递增且系数须为正。</source><translation>Invalid attenuation table line %1. Energies must increase and coefficients must be positive.</translation></message>
        <message><source>吸收系数表至少需要两个能量点。</source><translation>The attenuation table requires at least two energy points.</translation></message>
        <message><source>能量 %1 keV 超出吸收系数表的范围。</source><translation>Energy %1 keV is outside the attenuation table.</translation></message>
        <message><source>吸收表或默认 Kapton 修正需要正且有限的分析器能量。</source><translation>The table or default Kapton correction requires a positive, finite analyzer energy.</translation></message>
        <message><source>吸收修正的启用值须为布尔值。</source><translation>The absorption enabled flag must be a boolean.</translation></message>
        <message><source>吸收修正只支持法入射，入射角须为 0°。</source><translation>Absorption correction requires normal incidence (0°).</translation></message>
        <message><source>样品厚度和告警阈值须为正且有限，入口坐标须为有限值。</source><translation>Use a positive finite thickness and warning threshold and a finite entry coordinate.</translation></message>
        <message><source>分析器能量须为正且有限。</source><translation>Analyzer energy must be positive and finite.</translation></message>
        <message><source>两项薄膜吸收系数须同时填写，并为正且有限。</source><translation>Enter both foil coefficients as positive finite values.</translation></message>
        <message><source>入射和出射吸收系数须为正且有限。</source><translation>Incident and exit attenuation coefficients must be positive and finite.</translation></message>
        <message><source>请选择有效的吸收系数表。</source><translation>Select a valid attenuation table.</translation></message>
        <message><source>吸收模型须为常数或能量表。</source><translation>Select a constant or tabulated absorption model.</translation></message>
        <message><source>晶体散射角须为以晶体键索引的 JSON 对象。</source><translation>Crystal angles must be a JSON object indexed by crystal key.</translation></message>
        <message><source>吸收修正需要非空网格、晶体、加权能量点及有效箔厚。</source><translation>Absorption correction requires a grid, crystals, weighted energies and a valid foil thickness.</translation></message>
        <message><source>晶体 %1 缺少有效的前向散射角（0° ≤ θ &lt; 90°）。</source><translation>Crystal %1 needs a forward scattering angle (0° ≤ θ &lt; 90°).</translation></message>
        <message><source>相对吸收因子超出数值范围，无法修正。</source><translation>Relative transmission is outside the numerical range.</translation></message>
        <message><source>四维吸收修正需要逐通道重建 H，当前版本请只保留单晶体或关闭吸收。</source><translation>4D absorption would require reconstructing H per channel. Select a single crystal or disable absorption.</translation></message>
        <message><source>吸收修正需要正的总能量权重。</source><translation>Absorption correction requires positive total energy weight.</translation></message>
        <message><source>吸收修正：相对吸收因子超过告警阈值。</source><translation>Absorption correction: relative transmission exceeds the warning threshold.</translation></message>
        <message><source>四维吸收修正后强度超出数值范围。</source><translation>4D intensity after absorption correction is outside the numerical range.</translation></message>
        <message><source>吸收修正</source><translation>Absorption correction</translation></message>
        <message><source>启用吸收修正</source><translation>Apply absorption correction</translation></message>
        <message><source>常数</source><translation>Constant</translation></message>
        <message><source>能量表</source><translation>Energy table</translation></message>
        <message><source>吸收模型</source><translation>Absorption model</translation></message>
        <message><source>样品厚度 / mm</source><translation>Sample thickness / mm</translation></message>
        <message><source>入口 X / mm</source><translation>Entry X / mm</translation></message>
        <message><source>入射角 / °</source><translation>Incidence angle / °</translation></message>
        <message><source>入射吸收系数 / mm⁻¹</source><translation>Incident attenuation / mm⁻¹</translation></message>
        <message><source>出射吸收系数 / mm⁻¹</source><translation>Exit attenuation / mm⁻¹</translation></message>
        <message><source>吸收系数表</source><translation>Attenuation table</translation></message>
        <message><source>分析器能量 / keV</source><translation>Analyzer energy / keV</translation></message>
        <message><source>薄膜入射系数 / mm⁻¹</source><translation>Foil incident attenuation / mm⁻¹</translation></message>
        <message><source>薄膜出射系数 / mm⁻¹</source><translation>Foil exit attenuation / mm⁻¹</translation></message>
        <message><source>晶体散射角 / °</source><translation>Crystal scattering angles / °</translation></message>
        <message><source>相对因子告警阈值</source><translation>Relative factor warning threshold</translation></message>
    </context>
    <context>
        <name>ImagingConfig</name>
        <message>
            <source>预计算薄膜标定文件无效。</source>
            <translation>The precomputed foil calibration is invalid.</translation>
        </message>
        <message>
            <source>当前参数与预计算标定不一致。请恢复预设参数，或导入薄膜 NeXus 重新标定。</source>
            <translation>The current settings differ from the precomputed calibration. Restore the preset settings or import a foil NeXus scan to recalibrate.</translation>
        </message>
        <message>
            <source>晶体 %1 的 ROI 与预计算标定不一致。请使用随附的 ROI，或导入薄膜 NeXus 重新标定。</source>
            <translation>The ROI for crystal %1 differs from the precomputed calibration. Use the accompanying ROI scheme or import a foil NeXus scan to recalibrate.</translation>
        </message>
        <message>
            <source>扫描计划中的电机参数不完整：%1</source>
            <translation>The scan plan has incomplete motor parameters: %1</translation>
        </message>
        <message>
            <source>薄膜标定</source>
            <translation>Foil calibration</translation>
        </message>
        <message>
            <source>空白扫描</source>
            <translation>Blank scan</translation>
        </message>
        <message>
            <source>空白扫描至少需要两个不同的能量点。</source>
            <translation>A blank scan needs at least two different energy points.</translation>
        </message>
        <message>
            <source>共同覆盖的样品能量点不足两个。可关闭能区匹配，用独立薄膜空间响应重建。</source>
            <translation>Fewer than two sample energy points have shared coverage. Turn off energy matching to reconstruct with the foil's independent spatial response.</translation>
        </message>
        <message>
            <source>使用薄膜自身能区确定空间响应，积分全部 %1 个样品能量点。</source>
            <translation>Using the foil scan's own band for the spatial response and integrating all %1 sample energy points.</translation>
        </message>
        <message>
            <source>空白扣除仅覆盖其中 %1 个样品能量点。</source>
            <translation>Blank subtraction covers %1 of those sample energy points.</translation>
        </message>
        <message>
            <source>空间响应验证需要另一份独立的薄膜扫描。</source>
            <translation>Spatial response verification needs a separate foil scan.</translation>
        </message>
        <message>
            <source>按共同覆盖能区积分：%1–%2 keV，保留 %3/%4 个样品能量点，舍弃 %5 帧。</source>
            <translation>Integrating over shared coverage: %1–%2 keV, using %3 of %4 sample energy points and discarding %5 frames.</translation>
        </message>
        <message>
            <source>样品能区 %1–%2 keV 超出%3能区 %4–%5 keV。请选择覆盖整个样品能区的%3文件。</source>
            <translation>Sample energy range %1–%2 keV exceeds the reference coverage (%3, %4–%5 keV). Select a reference file that covers the full sample range.</translation>
        </message>
        <message>
            <source>样品成像</source>
            <translation>Sample imaging</translation>
        </message>
        <message>
            <source>请选择扫描轴与用途匹配的文件。</source>
            <translation>Select a file with scan axes appropriate for this input.</translation>
        </message>
        <message>
            <source>该扫描计划没有能量轴，不能用于当前需要能量积分的处理流程。</source>
            <translation>The scan plan has no energy axis, which this workflow requires for energy integration.</translation>
        </message>
        <message>
            <source>%1文件的扫描轴不匹配：
%2
实际：%3
所需轴：%4
%5</source>
            <translation>Scan axes do not match for the %1 file:
%2
Actual: %3
Required: %4
%5</translation>
        </message>
        <message>
            <source>%1文件的循环顺序与设置不符。
%2
文件（外到内）：%3
设置（外到内）：%4</source>
            <translation>Loop order does not match for the %1 file.
%2
File (outer to inner): %3
Settings (outer to inner): %4</translation>
        </message>
        <message>
            <source>%1的 %2 轴需要递增的扫描范围及至少两个点。</source>
            <translation>The %2 axis of %1 requires an increasing scan range with at least two points.</translation>
        </message>
        <message>
            <source>%1的 %2 轴逐帧坐标与 %3 个扫描点不匹配。请核对扫描范围和该层帧数。</source>
            <translation>The %2 frame coordinates for %1 do not match the %3 scan points. Check the scan range and frame count for this loop.</translation>
        </message>
        <message>
            <source>%1 扫描不完整：%2 个计划网格单元缺测；不以零填充。</source>
            <translation>Incomplete %1 scan: %2 planned grid cells are missing. Missing cells are not filled with zeros.</translation>
        </message>
        <message>
            <source>薄膜</source>
            <translation>foil</translation>
        </message>
        <message>
            <source>样品</source>
            <translation>sample</translation>
        </message>
        <message>
            <source>%1的 %2 层帧数须为 2 至 100000 的整数。</source>
            <translation>The %2 frame count for %1 must be an integer from 2 to 100000.</translation>
        </message>
        <message>
            <source>%1循环顺序须包含所需的每个轴，且每个轴只出现一次。</source>
            <translation>The loop order for %1 must contain each required axis exactly once.</translation>
        </message>
        <message>
            <source>三维成像需要薄膜标定扫描。请选择薄膜 NeXus 文件。</source>
            <translation>3D imaging needs a foil calibration scan. Select a foil NeXus file.</translation>
        </message>
    </context>
    <context>
        <name>ImagingDialog</name>
        <message>
            <source>成像结果不可用，已保留参数和结果路径：%1</source>
            <translation>Imaging results unavailable. Settings and result path retained: %1</translation>
        </message>
        <message><source>高级</source><translation>Advanced</translation></message>
        <message><source>计算线程</source><translation>Compute threads</translation></message>
        <message><source>复算边界</source><translation>Recompute Bounds</translation></message>
        <message><source>开始重建</source><translation>Start Reconstruction</translation></message>
        <message><source>校验输入</source><translation>Validate Inputs</translation></message>
        <message><source>已载入保存时的配置与结果，可点击「校验输入」重新核对原始文件。</source><translation>Loaded the saved configuration and results. Click Validate Inputs to check the source files again.</translation></message>
        <message><source>查看内容</source><translation>Views</translation></message>
        <message><source>光斑模型</source><translation>Spot Model</translation></message>
        <message><source>晶体</source><translation>Crystal</translation></message>
        <message><source>图像设置</source><translation>Image Settings</translation></message>
        <message><source>模型设置</source><translation>Model Settings</translation></message>
        <message><source>深度与低响应区</source><translation>Depth and Low-Response Regions</translation></message>
        <message><source>切片平面</source><translation>Slice plane</translation></message>
        <message><source>显示方式</source><translation>Display mode</translation></message>
        <message>
            <source>已取消诊断计算。</source>
            <translation>Diagnostic calculation canceled.</translation>
        </message>
        <message>
            <source>边界复算完成，点击「查看边界对照」检查收敛状态和形貌。</source>
            <translation>Boundary reconstructions complete. Open the comparison to inspect convergence and morphology.</translation>
        </message>
        <message>
            <source>选择独立空白扫描</source>
            <translation>Select an independent blank scan</translation>
        </message>
        <message>
            <source>选择目标能区的独立薄膜扫描</source>
            <translation>Select an independent foil scan in the target band</translation>
        </message>
        <message>
            <source>仅积分薄膜覆盖的样品能量点</source>
            <translation>Integrate only sample energies covered by the foil scan</translation>
        </message>
        <message>
            <source>目标能区独立薄膜（可选）</source>
            <translation>Independent target-band foil (optional)</translation>
        </message>
        <message>
            <source>相对散射强度</source>
            <translation>Relative scattering contrast</translation>
        </message>
        <message>
            <source>相对 Kapton 等效密度</source>
            <translation>Relative Kapton-equivalent density</translation>
        </message>
        <message>
            <source>未扣背景</source>
            <translation>No background subtraction</translation>
        </message>
        <message>
            <source>部分能量点已扣空白</source>
            <translation>Blank subtracted over partial coverage</translation>
        </message>
        <message>
            <source>已扣背景</source>
            <translation>Background subtracted</translation>
        </message>
        <message>
            <source>%1 × %2 × %3 · %4 · %5 · NNLS 残差 %6 · TV %7 · %8</source>
            <translation>%1 × %2 × %3 · %4 · %5 · NNLS residual %6 · TV %7 · %8</translation>
        </message>
        <message>
            <source>计数方差与背景</source>
            <translation>Counting variance and background</translation>
        </message>
        <message>
            <source>按传播计数方差加权（NNLS、增益与 TV）</source>
            <translation>Weight NNLS, gains and TV by propagated counting variance</translation>
        </message>
        <message>
            <source>σ 下限（积分信号单位）</source>
            <translation>Sigma floor (integrated signal units)</translation>
        </message>
        <message>
            <source>自动：方差下限取各晶体正方差均值的 1%</source>
            <translation>Automatic: 1% of mean positive variance for each crystal</translation>
        </message>
        <message>
            <source>独立空白扫描</source>
            <translation>Independent blank scan</translation>
        </message>
        <message>
            <source>空白曝光 / s</source>
            <translation>Blank exposure / s</translation>
        </message>
        <message>
            <source>使用样品曝光时间</source>
            <translation>Use sample exposure</translation>
        </message>
        <message>
            <source>背景区 [Ymin,Ymax,Zmin,Zmax] / mm</source>
            <translation>Background [Ymin,Ymax,Zmin,Zmax] / mm</translation>
        </message>
        <message>
            <source>查看边界对照</source>
            <translation>View boundary comparison</translation>
        </message>
        <message>
            <source>增益与边界稳定性</source>
            <translation>Gain and boundary stability</translation>
        </message>
        <message>
            <source>%1 × %2 × %3 · %4 · 相对 Kapton 等效密度 · NNLS 残差 %5 · TV %6 · %7</source>
            <translation>%1 × %2 × %3 · %4 · Relative Kapton-equivalent density · NNLS residual %5 · TV %6 · %7</translation>
        </message>
        <message>
            <source>已校正独立背景</source>
            <translation>Independent background correction applied</translation>
        </message>
        <message>
            <source>未指定样品背景</source>
            <translation>No sample background specified</translation>
        </message>
        <message>
            <source>正在读取分组重建数据…</source>
            <translation>Loading crystal-group reconstruction data…</translation>
        </message>
        <message>
            <source>晶体分组、增益与边界对照</source>
            <translation>Crystal groups, gains and boundaries</translation>
        </message>
        <message>
            <source>共同覆盖 %1/%2 个 X 位置。表中质心按强度加权，左右边界为轴向投影主峰的半高交点，单位 mm。截断的交点留空。图中显示各次复算达到体峰值 50% 的区域。</source>
            <translation>Shared coverage: %1/%2 X positions. Centroids are intensity weighted. Boundaries are the half-maximum crossings of the main projected peak in mm. Truncated crossings are blank. The image shows voxels reaching 50% of each volume peak.</translation>
        </message>
        <message>
            <source>查看分组</source>
            <translation>Group members</translation>
        </message>
        <message>
            <source>参与复算的晶体</source>
            <translation>Crystals in each group</translation>
        </message>
        <message>
            <source> 可用于对照的收敛复算：A 组 %1 次，B 组 %2 次。</source>
            <translation> Converged runs: group A %1, group B %2.</translation>
        </message>
        <message>
            <source>收敛复算出现比例（%1 次）</source>
            <translation>Occurrence in converged runs (%1)</translation>
        </message>
        <message>
            <source>全部试算出现比例（%1 次）</source>
            <translation>Occurrence in all signal-bearing runs (%1)</translation>
        </message>
        <message>
            <source>X 切片</source>
            <translation>X slice</translation>
        </message>
        <message>
            <source>组</source>
            <translation>Group</translation>
        </message>
        <message>
            <source>锚点</source>
            <translation>Anchor</translation>
        </message>
        <message>
            <source>TV 倍数</source>
            <translation>TV multiplier</translation>
        </message>
        <message>
            <source>质心</source>
            <translation>Centroid</translation>
        </message>
        <message>
            <source>左边界</source>
            <translation>Left edge</translation>
        </message>
        <message>
            <source>右边界</source>
            <translation>Right edge</translation>
        </message>
        <message>
            <source>厚度</source>
            <translation>Thickness</translation>
        </message>
        <message>
            <source>增益未收敛</source>
            <translation>Gain fit did not converge</translation>
        </message>
        <message>
            <source>NNLS 未收敛</source>
            <translation>NNLS did not converge</translation>
        </message>
        <message>
            <source>TV 未收敛</source>
            <translation>TV did not converge</translation>
        </message>
        <message>
            <source>无信号</source>
            <translation>No signal</translation>
        </message>
        <message>
            <source>首选锚点、TV ×1，B 减 A：质心差 %1 mm，厚度差 %2 mm。%3</source>
            <translation>Primary anchors at TV ×1 (B minus A): centroid difference %1 mm, thickness difference %2 mm. %3</translation>
        </message>
        <message>
            <source>该对照缺少两组均收敛的结果。</source>
            <translation>This comparison lacks converged results in both groups.</translation>
        </message>
        <message>
            <source>无共同覆盖或无可用复算</source>
            <translation>No shared coverage or available runs</translation>
        </message>
        <message>
            <source>已取消薄箔计算。</source>
            <translation>Foil calculation canceled.</translation>
        </message>
        <message>
            <source>光斑模型比较完成，已保存逐晶体报告。</source>
            <translation>Spot model comparison complete. Per-crystal report saved.</translation>
        </message>
        <message>
            <source>晶体光斑模型（PSF）</source>
            <translation>Crystal point spread function (PSF)</translation>
        </message>
        <message>
            <source>用薄箔留出误差自动选择模型</source>
            <translation>Select models by held-out foil error</translation>
        </message>
        <message>
            <source>用已有标定比较模型</source>
            <translation>Compare models on saved calibration</translation>
        </message>
        <message>
            <source>光斑模型与质心轨迹</source>
            <translation>Spot models and centroid trajectories</translation>
        </message>
        <message>
            <source>恒定高斯</source>
            <translation>Constant Gaussian</translation>
        </message>
        <message>
            <source>变宽度、变幅度高斯</source>
            <translation>Varying-width and amplitude Gaussian</translation>
        </message>
        <message>
            <source>实测模板插值</source>
            <translation>Interpolated measured template</translation>
        </message>
        <message>
            <source>采用模型：%1</source>
            <translation>Reconstruction model: %1</translation>
        </message>
        <message>
            <source> · 本次标定比较推荐：%1</source>
            <translation> · Calibration comparison selects %1</translation>
        </message>
        <message>
            <source> · %1 个留出位置 · 整幅 ROI 相对误差：%2</source>
            <translation> · %1 held-out positions · Relative whole-ROI errors: %2</translation>
        </message>
        <message>
            <source> · 部分留出轮次无法标定，保留基线</source>
            <translation> · Incomplete calibration folds, retaining the baseline</translation>
        </message>
        <message>
            <source> · 本次重建使用固定基线</source>
            <translation> · Fixed baseline used for this reconstruction</translation>
        </message>
        <message>
            <source> · 模板未参评：合格位置 %1/8</source>
            <translation> · Template excluded: %1/8 valid positions</translation>
        </message>
        <message>
            <source> · 模板未参评：不对称指标 %1，门限 0.12</source>
            <translation> · Template excluded: asymmetry %1, threshold 0.12</translation>
        </message>
        <message>
            <source> · 模板未参评：区间内有效留出预测少于 3 次</source>
            <translation> · Template excluded: fewer than three interior interpolation tests</translation>
        </message>
        <message>
            <source>TV 未收敛，主结果采用 NNLS</source>
            <translation>TV did not converge, using NNLS</translation>
        </message>
        <message>
            <source>算法</source>
            <translation>Method</translation>
        </message>
        <message>
            <source>已知位置响应低于显示阈值</source>
            <translation>Foil response below display threshold</translation>
        </message>
        <message>
            <source>相对灵敏度</source>
            <translation>Relative sensitivity</translation>
        </message>
        <message>
            <source>已取消深度分辨率验证。</source>
            <translation>Depth validation canceled.</translation>
        </message>
        <message>
            <source>薄箔留出验证完成，报告已保存。</source>
            <translation>Held-out foil validation complete. Report saved.</translation>
        </message>
        <message>
            <source>验证完成，报告可在当前窗口查看。%1</source>
            <translation>Validation complete. The report is available in this window. %1</translation>
        </message>
        <message>
            <source>半透明标记低响应区</source>
            <translation>Shade low-response depths</translation>
        </message>
        <message>
            <source>以全 X 峰值的百分比定义低响应区，仅影响显示。</source>
            <translation>Display threshold as a percentage of peak X sensitivity.</translation>
        </message>
        <message>
            <source>深度分辨率验证</source>
            <translation>Validate depth resolution</translation>
        </message>
        <message>
            <source>逐个留出薄箔位置进行重建，完成后在结果目录保存 depth_validation.json。</source>
            <translation>Reconstruct each held-out foil position and save depth_validation.json in the result directory.</translation>
        </message>
        <message>
            <source>查看逐点报告</source>
            <translation>View report</translation>
        </message>
        <message>
            <source>拟合未收敛</source>
            <translation>Fit did not converge</translation>
        </message>
        <message>
            <source>未检出峰</source>
            <translation>No peak detected</translation>
        </message>
        <message>
            <source>半高处超出网格</source>
            <translation>Half-maximum crossing outside grid</translation>
        </message>
        <message>
            <source>存在多个半高峰区</source>
            <translation>Multiple lobes above half maximum</translation>
        </message>
        <message>
            <source>没有可用的 X 灵敏度数据。</source>
            <translation>X sensitivity unavailable.</translation>
        </message>
        <message>
            <source>X = %1 mm   ·   网格间距 %2 mm   ·   灵敏度 %3（峰值的 %4%）</source>
            <translation>X = %1 mm   ·   Grid spacing %2 mm   ·   Sensitivity %3 (%4% of peak)</translation>
        </message>
        <message>
            <source>尚无薄箔定位实测结果。</source>
            <translation>No foil validation measurements yet.</translation>
        </message>
        <message>
            <source>最近实测薄箔 %1 mm（相距 %2 mm） · %3 定位偏差 %4 mm · FWHM %5 mm</source>
            <translation>Nearest foil %1 mm (distance %2 mm) · %3 position bias %4 mm · FWHM %5 mm</translation>
        </message>
        <message>
            <source>正在读取薄箔标定数据…</source>
            <translation>Reading foil calibration data…</translation>
        </message>
        <message>
            <source>薄箔留出验证 · %1</source>
            <translation>Held-out foil validation · %1</translation>
        </message>
        <message>
            <source>每行留出一个薄箔位置，其余位置重新拟合标定。偏差 = 恢复峰位 − 已知位置。峰宽为单条深度剖面的半高全宽，含薄箔自身厚度（%1 mm）。</source>
            <translation>Each row holds out one foil position and recalibrates on the others. Bias = recovered peak position − known position. FWHM describes a single depth profile and includes the finite foil thickness (%1 mm).</translation>
        </message>
        <message>
            <source>薄箔 X (mm)</source>
            <translation>Foil X (mm)</translation>
        </message>
        <message>
            <source>恢复 X (mm)</source>
            <translation>Recovered X (mm)</translation>
        </message>
        <message>
            <source>偏差 (mm)</source>
            <translation>Bias (mm)</translation>
        </message>
        <message>
            <source>FWHM (mm)</source>
            <translation>FWHM (mm)</translation>
        </message>
        <message>
            <source>网格间距 (mm)</source>
            <translation>Grid spacing (mm)</translation>
        </message>
        <message>
            <source>晶体数</source>
            <translation>Crystals</translation>
        </message>
        <message>
            <source>已收敛</source>
            <translation>Converged</translation>
        </message>
        <message>
            <source>成像处理 — 薄膜标定与三维联合反演 — XRI</source>
            <translation>Imaging — Foil Calibration and 3D Joint Inversion — XRI</translation>
        </message>
        <message>
            <source>已取消等值面提取。</source>
            <translation>Isosurface extraction canceled.</translation>
        </message>
        <message>
            <source>当前阈值没有等值面，请调整阈值。</source>
            <translation>No isosurface at this threshold. Adjust the threshold.</translation>
        </message>
        <message>
            <source>等值面已生成，共 %1 个三角形。</source>
            <translation>Isosurface generated with %1 triangles.</translation>
        </message>
        <message>
            <source>输入校验通过：薄膜与样品网格完整，能量范围匹配。输出目录须为尚不存在的新目录。</source>
            <translation>Inputs validated. Foil and sample grids are complete and energy ranges match. Choose an output directory that does not yet exist.</translation>
        </message>
        <message>
            <source>输入校验通过。%1</source>
            <translation>Inputs validated. %1</translation>
        </message>
        <message>
            <source>重建已保存：%1；主结果采用 %2。请结合残差、灵敏度和收敛状态检查。</source>
            <translation>Reconstruction saved: %1. Primary result: %2. Review the residuals, sensitivity, and convergence.</translation>
        </message>
        <message>
            <source>载入已有方案…</source>
            <translation>Load existing configuration…</translation>
        </message>
        <message>
            <source>保存当前配置…</source>
            <translation>Save current configuration…</translation>
        </message>
        <message>
            <source>查看已有重建…</source>
            <translation>View existing reconstruction…</translation>
        </message>
        <message>
            <source>请先选择样品文件。</source>
            <translation>Select a sample file first.</translation>
        </message>
        <message>
            <source>成像数据处理</source>
            <translation>Imaging data processing</translation>
        </message>
        <message>
            <source>此样品尚无共用 ROI 草稿，请先选取或载入已有方案。</source>
            <translation>This sample has no shared ROI draft. Select ROIs or load an existing scheme first.</translation>
        </message>
        <message>
            <source>浏览…</source>
            <translation>Browse…</translation>
        </message>
        <message>
            <source>选择结果的父目录</source>
            <translation>Choose the parent directory for results</translation>
        </message>
        <message>
            <source>选择 %1</source>
            <translation>Select %1</translation>
        </message>
        <message>
            <source>结果与诊断</source>
            <translation>Results and diagnostics</translation>
        </message>
        <message>
            <source>新输出目录</source>
            <translation>New output directory</translation>
        </message>
        <message>
            <source>保存各晶体正演矩阵、预测和残差</source>
            <translation>Save per-crystal forward matrices, predictions, and residuals</translation>
        </message>
        <message>
            <source>保存诊断 PNG</source>
            <translation>Save diagnostics as PNG</translation>
        </message>
        <message>
            <source>同时保存 Avizo 体数据（.am）</source>
            <translation>Also save Avizo volume (.am)</translation>
        </message>
        <message>
            <source>主输出：相对 Kapton 等效弹性散射密度 I(X,Y,Z)。能量已积分；样品背景未扣除。完整坐标保留，不追加几何裁剪、阈值分割、对称清理或平滑。</source>
            <translation>Primary output: relative Kapton-equivalent elastic scattering density I(X,Y,Z). Energy is integrated. Sample background is retained. The full grid is preserved without geometric cropping, threshold segmentation, symmetry cleanup, or smoothing.</translation>
        </message>
        <message>
            <source>1 文件与 ROI</source>
            <translation>1 Files and ROI</translation>
        </message>
        <message>
            <source>连续移动椭圆高斯 PSF</source>
            <translation>Continuously moving elliptical Gaussian PSF</translation>
        </message>
        <message>
            <source>最小相对峰高</source>
            <translation>Minimum relative peak height</translation>
        </message>
        <message>
            <source>最低拟合 R²</source>
            <translation>Minimum fit R²</translation>
        </message>
        <message>
            <source>中心距边界 / pixel</source>
            <translation>Center clearance from edge / pixels</translation>
        </message>
        <message>
            <source>最少合格观测</source>
            <translation>Minimum accepted observations</translation>
        </message>
        <message>
            <source>轨迹最大 RMS / pixel</source>
            <translation>Maximum trajectory RMS / pixels</translation>
        </message>
        <message>
            <source>σ 边界 [min,max]</source>
            <translation>σ bounds [min,max]</translation>
        </message>
        <message>
            <source>单幅拟合调用上限</source>
            <translation>Maximum fit evaluations per image</translation>
        </message>
        <message>
            <source>薄膜位置是标定观测，不是恢复 X 层数。中间位置由单个移动光斑与线性质心轨迹生成；拟合的常数背景不进入正演核。</source>
            <translation>Foil positions are calibration observations. They do not set the number of reconstructed X planes. Intermediate positions come from one moving spot and a linear centroid trajectory. The fitted constant background is excluded from the forward kernel.</translation>
        </message>
        <message>
            <source>联合非负最小二乘与晶体增益</source>
            <translation>Joint nonnegative least squares and crystal gains</translation>
        </message>
        <message>
            <source>样品 X 步长 / mm</source>
            <translation>Sample X step / mm</translation>
        </message>
        <message>
            <source>自动使用合格晶体样品长度/像素的中位数</source>
            <translation>Use the median sample length per pixel across accepted crystals</translation>
        </message>
        <message>
            <source>交替拟合相对晶体增益</source>
            <translation>Alternate fitting of relative crystal gains</translation>
        </message>
        <message>
            <source>固定增益 = 1 的锚点</source>
            <translation>Anchor with fixed gain = 1</translation>
        </message>
        <message>
            <source>增益边界 [min,max]</source>
            <translation>Gain bounds [min,max]</translation>
        </message>
        <message>
            <source>增益迭代上限</source>
            <translation>Maximum gain iterations</translation>
        </message>
        <message>
            <source>增益相对变化容差</source>
            <translation>Relative gain change tolerance</translation>
        </message>
        <message>
            <source>NNLS 迭代上限</source>
            <translation>Maximum NNLS iterations</translation>
        </message>
        <message>
            <source>投影 KKT 容差</source>
            <translation>Projected KKT tolerance</translation>
        </message>
        <message>
            <source>固定增益的非负 TV 反演</source>
            <translation>Nonnegative TV inversion with fixed gains</translation>
        </message>
        <message>
            <source>启用 TV 正则化</source>
            <translation>Enable TV regularization</translation>
        </message>
        <message>
            <source>显式 λ</source>
            <translation>Explicit λ</translation>
        </message>
        <message>
            <source>使用相对尺度规则计算 λ</source>
            <translation>Calculate λ from the relative scale</translation>
        </message>
        <message>
            <source>相对尺度比例</source>
            <translation>Relative scale factor</translation>
        </message>
        <message>
            <source>TV 迭代上限</source>
            <translation>Maximum TV iterations</translation>
        </message>
        <message>
            <source>原始 / 对偶变化容差</source>
            <translation>Primal / dual change tolerance</translation>
        </message>
        <message>
            <source>2 重建参数</source>
            <translation>2 Reconstruction Settings</translation>
        </message>
        <message>
            <source>排除选中编号</source>
            <translation>Exclude selected IDs</translation>
        </message>
        <message>
            <source>撤销所选额外排除</source>
            <translation>Undo extra exclusions for selected IDs</translation>
        </message>
        <message>
            <source>原编号</source>
            <translation>Original ID</translation>
        </message>
        <message>
            <source>标签 / 锚点键</source>
            <translation>Label / anchor key</translation>
        </message>
        <message>
            <source>状态</source>
            <translation>Status</translation>
        </message>
        <message>
            <source>像素</source>
            <translation>Pixels</translation>
        </message>
        <message>
            <source>PSF</source>
            <translation>PSF</translation>
        </message>
        <message>
            <source>RMS / pixel</source>
            <translation>RMS / pixel</translation>
        </message>
        <message>
            <source>增益</source>
            <translation>Gain</translation>
        </message>
        <message>
            <source>拒绝原因</source>
            <translation>Rejection reason</translation>
        </message>
        <message>
            <source>3 输入与标定检查</source>
            <translation>3 Input and Calibration Checks</translation>
        </message>
        <message>
            <source>主结果</source>
            <translation>Primary result</translation>
        </message>
        <message>
            <source>切片</source>
            <translation>Slice</translation>
        </message>
        <message>
            <source>沿法向求和投影</source>
            <translation>Sum projection along the normal</translation>
        </message>
        <message>
            <source>切片索引</source>
            <translation>Slice index</translation>
        </message>
        <message>
            <source>signed log1p 显示</source>
            <translation>Signed log1p display</translation>
        </message>
        <message>
            <source>在主窗口查看 HDF5</source>
            <translation>View HDF5 in main window</translation>
        </message>
        <message>
            <source>4 剖面分析</source>
            <translation>4 Section Analysis</translation>
        </message>
        <message>
            <source>输入相对密度，可使用科学计数法。</source>
            <translation>Enter a relative density. Scientific notation is accepted.</translation>
        </message>
        <message>
            <source>保存旋转 GIF…</source>
            <translation>Save rotating GIF…</translation>
        </message>
        <message>
            <source>从当前视角绕 Z 轴旋转，只导出白底模型。</source>
            <translation>Export the model on a white background, rotating around Z from the current view.</translation>
        </message>
        <message>
            <source>保存旋转 GIF</source>
            <translation>Save rotating GIF</translation>
        </message>
        <message>
            <source>每转一圈的时间（秒）</source>
            <translation>Seconds per revolution</translation>
        </message>
        <message>
            <source>GIF 动图 (*.gif)</source>
            <translation>Animated GIF (*.gif)</translation>
        </message>
        <message>
            <source>正在导出旋转 GIF…</source>
            <translation>Exporting rotating GIF…</translation>
        </message>
        <message>
            <source>取消导出</source>
            <translation>Cancel export</translation>
        </message>
        <message>
            <source>正在取消 GIF 导出…</source>
            <translation>Canceling GIF export…</translation>
        </message>
        <message>
            <source>已取消 GIF 导出。</source>
            <translation>GIF export canceled.</translation>
        </message>
        <message>
            <source>旋转 GIF 已保存到 %1</source>
            <translation>Rotating GIF saved to %1</translation>
        </message>
        <message>
            <source>无法保存旋转 GIF（%1）。</source>
            <translation>Could not save the rotating GIF (%1).</translation>
        </message>
        <message>
            <source>生成等值面</source>
            <translation>Generate isosurface</translation>
        </message>
        <message>
            <source>体数据</source>
            <translation>Volume</translation>
        </message>
        <message>
            <source>密度阈值</source>
            <translation>Density threshold</translation>
        </message>
        <message>
            <source>5 三维模型</source>
            <translation>5 3D Model</translation>
        </message>
        <message>
            <source>X 灵敏度</source>
            <translation>X sensitivity</translation>
        </message>
        <message>
            <source>质心轨迹</source>
            <translation>Centroid trajectory</translation>
        </message>
        <message>
            <source>Gram 特征值</source>
            <translation>Gram eigenvalues</translation>
        </message>
        <message>
            <source>运行日志</source>
            <translation>Run log</translation>
        </message>
        <message>
            <source>完整摘要</source>
            <translation>Full summary</translation>
        </message>
        <message>
            <source>6 日志</source>
            <translation>6 Log</translation>
        </message>
        <message>
            <source>仅校验输入</source>
            <translation>Validate inputs only</translation>
        </message>
        <message>
            <source>取消计算</source>
            <translation>Cancel processing</translation>
        </message>
        <message>
            <source>上一步</source>
            <translation>Previous</translation>
        </message>
        <message>
            <source>下一步</source>
            <translation>Next</translation>
        </message>
        <message>
            <source>关闭</source>
            <translation>Close</translation>
        </message>
        <message>
            <source>正在取消，等待当前读取或迭代结束…</source>
            <translation>Canceling after the current read or iteration…</translation>
        </message>
        <message>
            <source>载入已有方案</source>
            <translation>Load existing configuration</translation>
        </message>
        <message>
            <source>保存成像配置</source>
            <translation>Save imaging configuration</translation>
        </message>
        <message>
            <source>配置已保存：%1</source>
            <translation>Configuration saved: %1</translation>
        </message>
        <message>
            <source>选择成像结果目录</source>
            <translation>Choose Imaging Result Directory</translation>
        </message>
        <message>
            <source>正在校验输入…</source>
            <translation>Validating inputs…</translation>
        </message>
        <message>
            <source>正在运行完整成像流程…</source>
            <translation>Running the full imaging workflow…</translation>
        </message>
        <message>
            <source>排除</source>
            <translation>Excluded</translation>
        </message>
        <message>
            <source>参与标定</source>
            <translation>Used in calibration</translation>
        </message>
        <message>
            <source>%1（%2 点）</source>
            <translation>%1 (%2 points)</translation>
        </message>
        <message>
            <source>%1（外 → 内） %2 · 共 %3 帧</source>
            <translation>%1 (outer → inner) %2 · %3 frames</translation>
        </message>
        <message>
            <source>薄膜标定</source>
            <translation>Foil calibration</translation>
        </message>
        <message>
            <source>样品成像</source>
            <translation>Sample imaging</translation>
        </message>
        <message>
            <source>额外排除列表已更新。共用 ROI 中的人工失效仍保持排除；请重新校验。</source>
            <translation>Extra exclusions updated. Crystals marked invalid in the shared ROI remain excluded. Validate the inputs again.</translation>
        </message>
        <message>
            <source>TV（已收敛）</source>
            <translation>TV (converged)</translation>
        </message>
        <message>
            <source>TV 最后迭代（未收敛）</source>
            <translation>Final TV iterate (not converged)</translation>
        </message>
        <message>
            <source>%1 × %2 × %3 · %4 · 相对 Kapton 等效密度 · NNLS 残差 %5 · TV %6 · 样品背景未扣除；完整范围保留，无几何后处理。</source>
            <translation>%1 × %2 × %3 · %4 · Relative Kapton-equivalent density · NNLS residual %5 · TV %6 · Sample background retained. Full range, without geometric postprocessing.</translation>
        </message>
        <message>
            <source>收敛</source>
            <translation>Converged</translation>
        </message>
        <message>
            <source>未收敛，主结果回退 NNLS</source>
            <translation>Not converged. NNLS is the primary result.</translation>
        </message>
        <message>
            <source>完整 X 范围的灵敏度（含增益和 Δx / 薄膜厚度）</source>
            <translation>Sensitivity over the full X range (includes gain and Δx / foil thickness)</translation>
        </message>
        <message>
            <source>Gram 特征值 · 数值秩 %1 / %2 · 相对阈值 1e−14</source>
            <translation>Gram eigenvalues · Numerical rank %1 / %2 · Relative cutoff 1e−14</translation>
        </message>
        <message>
            <source>合格</source>
            <translation>Accepted</translation>
        </message>
        <message>
            <source>拒绝</source>
            <translation>Rejected</translation>
        </message>
        <message>
            <source>密度范围 %1 至 %2</source>
            <translation>Density range %1 to %2</translation>
        </message>
        <message>
            <source>输入密度阈值后，点击「生成等值面」。</source>
            <translation>Enter a density threshold, then select Generate isosurface.</translation>
        </message>
        <message>
            <source>当前体数据的密度恒定，无法提取等值面。</source>
            <translation>The volume has a constant density, so no isosurface can be extracted.</translation>
        </message>
        <message>
            <source>阈值须介于 %1 和 %2 之间。</source>
            <translation>The threshold must be between %1 and %2.</translation>
        </message>
        <message>
            <source>正在提取三维等值面…</source>
            <translation>Extracting the 3D isosurface…</translation>
        </message>
        <message>
            <source>已载入保存时的配置与结果；可点击“仅校验输入”重新核对原始文件。</source>
            <translation>Loaded the saved configuration and results. Select Validate inputs only to recheck the original files.</translation>
        </message>
        <message>
            <source>已只读载入已有成像结果：%1</source>
            <translation>Loaded existing imaging result in read-only mode: %1</translation>
        </message>
        <message>
            <source>%1 · 阈值 %2</source>
            <translation>%1 · Threshold %2</translation>
        </message>
        <message>
            <source>1 数据与 ROI</source>
            <translation>1 Data and ROI</translation>
        </message>
        <message>
            <source>参数已变更，需重新校验或重建。</source>
            <translation>Parameters changed. Validate or reconstruct again.</translation>
        </message>
        <message>
            <source>已载入方案 %1</source>
            <translation>Configuration loaded: %1</translation>
        </message>
        <message>
            <source>空白区域至少覆盖两个样品位置。</source>
            <translation>The blank region must cover at least two sample positions.</translation>
        </message>
        <message><source>能量带</source><translation>Energy band</translation></message>
        <message><source>积分模式</source><translation>Integration mode</translation></message>
        <message><source>全能区</source><translation>Full range</translation></message>
        <message><source>单能量</source><translation>Single energy</translation></message>
        <message><source>能量区间</source><translation>Energy windows</translation></message>
        <message><source>能量输入</source><translation>Energy input</translation></message>
        <message><source>入射能量</source><translation>Incident energy</translation></message>
        <message><source>能量损失</source><translation>Energy loss</translation></message>
        <message><source>入射能量 / keV</source><translation>Incident energy / keV</translation></message>
        <message><source>能量损失 / eV</source><translation>Energy loss / eV</translation></message>
        <message><source>分析器能量 / keV</source><translation>Analyzer energy / keV</translation></message>
        <message><source>能量区间 / keV</source><translation>Energy windows / keV</translation></message>
        <message><source>单一能量损失要求所有采用晶体的分析器能量一致，否则请限制晶体或改用区间模式。</source><translation>Fixed energy loss requires a common analyzer energy. Restrict the crystals or select window mode.</translation></message>
        <message>
            <source>三维成像需要薄膜标定扫描。请选择薄膜 NeXus 文件。</source>
            <translation>3D imaging needs a foil calibration scan. Select a foil NeXus file.</translation>
        </message>
        <message><source>按当前 X 范围导出白底模型，绕 Z 轴旋转。</source><translation>Export the current X range on a white background, rotating about Z.</translation></message>
        <message>
            <source>数据与 ROI</source>
            <translation>Data + ROI</translation>
        </message>
        <message>
            <source>重建参数</source>
            <translation>Reconstruction</translation>
        </message>
        <message>
            <source>标定检查</source>
            <translation>Input checks</translation>
        </message>
        <message>
            <source>剖面</source>
            <translation>Profiles</translation>
        </message>
        <message>
            <source>三维模型</source>
            <translation>3D model</translation>
        </message>
        <message>
            <source>日志</source>
            <translation>Log</translation>
        </message>
    </context>
    <context>
        <name>ImagingIO</name>
        <message>
            <source>操作已取消。</source>
            <translation>Operation canceled.</translation>
        </message>
        <message>
            <source>写入失败：%1</source>
            <translation>Write failed: %1</translation>
        </message>
        <message>
            <source>无法新建 HDF5 文件：%1</source>
            <translation>Could not create HDF5 file: %1</translation>
        </message>
        <message>
            <source>无法以只读模式打开 HDF5 文件：%1</source>
            <translation>Could not open HDF5 file in read-only mode: %1</translation>
        </message>
        <message>
            <source>需要一维 HDF5 字符串标签数组：%1</source>
            <translation>Expected a one-dimensional HDF5 string label array: %1</translation>
        </message>
        <message>
            <source>HDF5 晶体标签过长。</source>
            <translation>An HDF5 crystal label is too long.</translation>
        </message>
    </context>
    <context>
        <name>SavePaths</name>
        <message><source>输出已存在或路径无效，请选择新路径。&#10;%1</source><translation>The output already exists or the path is invalid. Choose a new path.&#10;%1</translation></message>
        <message><source>输出已存在，请选择新路径。</source><translation>The output already exists. Choose a new path.</translation></message>
    </context>
    <context>
        <name>Isosurface</name>
        <message>
            <source>等值面输入无效。</source>
            <translation>Invalid isosurface input.</translation>
        </message>
        <message>
            <source>等值面需要与体数据一致的三维坐标轴。</source>
            <translation>Isosurface extraction requires three coordinate axes that match the volume.</translation>
        </message>
        <message>
            <source>等值面的空间坐标须有限且严格递增。</source>
            <translation>Isosurface coordinates must be finite and strictly increasing.</translation>
        </message>
        <message>
            <source>等值面过于复杂，请调整阈值或使用较粗的 X 网格。</source>
            <translation>The isosurface is too complex. Adjust the threshold or use a coarser X grid.</translation>
        </message>
    </context>
    <context>
        <name>MainWindow</name>
        <message>
            <source>谱预测</source>
            <translation>Spectrum Prediction</translation>
        </message>
        <message>
            <source>用 DABAX 或截面文件预测谱线和计数率</source>
            <translation>Predict spectra and count rates from DABAX or a cross-section file</translation>
        </message>
        <message>
            <source>谱预测 · %1</source>
            <translation>Spectrum prediction · %1</translation>
        </message>
        <message>
            <source>预测谱加入数据比较 · %1</source>
            <translation>Added predicted spectrum to comparison · %1</translation>
        </message>
        <message>
            <source>返回 IXS 衬度</source>
            <translation>Back to IXS Contrast</translation>
        </message>
        <message>
            <source>IXS 衬度</source>
            <translation>IXS Contrast</translation>
        </message>
        <message>
            <source>工作区切换</source>
            <translation>Workspace navigation</translation>
        </message>
        <message>
            <source>返回分析</source>
            <translation>Back to analysis</translation>
        </message>
        <message>
            <source>返回%1</source>
            <translation>Back to %1</translation>
        </message>
        <message>
            <source>ROI 扫描文件离线：%1</source>
            <translation>ROI scan is offline: %1</translation>
        </message>
        <message>
            <source>XRI 项目</source>
            <translation>XRI project</translation>
        </message>
        <message>
            <source>导入扫描…</source>
            <translation>Import scans…</translation>
        </message>
        <message>
            <source>先选择分析模块，再在模块中选择样品。</source>
            <translation>Open an analysis module, then select a sample in that module.</translation>
        </message>
        <message>
            <source>第 %1 步 · </source>
            <translation>Step %1 · </translation>
        </message>
        <message>
            <source>结果文件离线</source>
            <translation>Result file offline</translation>
        </message>
        <message>
            <source>已分箱，随项目保存</source>
            <translation>Binned, pending project save</translation>
        </message>
        <message>
            <source>已记录输入校验</source>
            <translation>Input checks saved</translation>
        </message>
        <message>
            <source>新建项目</source>
            <translation>New project</translation>
        </message>
        <message>
            <source>新项目.xri</source>
            <translation>New project.xri</translation>
        </message>
        <message>
            <source>新建项目 %1</source>
            <translation>Created project %1</translation>
        </message>
        <message>
            <source>尚未保存 · Ctrl+S 保存整个项目</source>
            <translation>Unsaved · Ctrl+S saves the entire project</translation>
        </message>
        <message>
            <source>模块、样品与测量</source>
            <translation>Modules, samples and measurements</translation>
        </message>
        <message>
            <source>项目内容</source>
            <translation>Project contents</translation>
        </message>
        <message>
            <source>数据与进度</source>
            <translation>Data and progress</translation>
        </message>
        <message>
            <source>项目日志 · %1 条</source>
            <translation>Project log · %1 entries</translation>
        </message>
        <message>
            <source>未开始</source>
            <translation>Not started</translation>
        </message>
        <message>
            <source>已记录参数</source>
            <translation>Settings saved</translation>
        </message>
        <message>
            <source>已记录参数与结果</source>
            <translation>Settings and results saved</translation>
        </message>
        <message>
            <source>本项目已导入 %1 个扫描文件</source>
            <translation>Scan files imported into this project: %1</translation>
        </message>
        <message>
            <source>未添加测量</source>
            <translation>No measurements</translation>
        </message>
        <message>
            <source>%1 项测量</source>
            <translation>%1 measurements</translation>
        </message>
        <message>
            <source>%1 个扫描</source>
            <translation>%1 scans</translation>
        </message>
        <message>
            <source>原始谱</source>
            <translation>Original spectrum</translation>
        </message>
        <message>
            <source>扣背景谱</source>
            <translation>Background-subtracted spectrum</translation>
        </message>
        <message>
            <source>%1 条谱线</source>
            <translation>%1 spectra</translation>
        </message>
        <message>
            <source>打开所选</source>
            <translation>Open selection</translation>
        </message>
        <message>
            <source>IXS · %1</source>
            <translation>IXS · %1</translation>
        </message>
        <message>
            <source>未命名项目</source>
            <translation>Untitled project</translation>
        </message>
        <message>
            <source>项目(&amp;P)</source>
            <translation>&amp;Project</translation>
        </message>
        <message>
            <source>新建项目…</source>
            <translation>New project…</translation>
        </message>
        <message>
            <source>打开项目…</source>
            <translation>Open project…</translation>
        </message>
        <message>
            <source>打开项目</source>
            <translation>Open project</translation>
        </message>
        <message>
            <source>XRI 项目 (*.xri);;旧版工作区与样品 (*.workspace.json *.sample.json);;JSON (*.json)</source>
            <translation>XRI projects (*.xri);;Legacy workspaces and samples (*.workspace.json *.sample.json);;JSON (*.json)</translation>
        </message>
        <message>
            <source>打开项目工作区</source>
            <translation>Open project folder</translation>
        </message>
        <message>
            <source>项目工作区不可用：%1</source>
            <translation>Project workspace unavailable: %1</translation>
        </message>
        <message>
            <source>导入扫描(&amp;I)…</source>
            <translation>&amp;Import scans…</translation>
        </message>
        <message>
            <source>保存项目</source>
            <translation>Save project</translation>
        </message>
        <message>
            <source>工作区</source>
            <translation>Workspace</translation>
        </message>
        <message>
            <source>新建或打开项目，也可以直接进入谱学，选择样品和测量。</source>
            <translation>Create or open a project, or go straight to Spectroscopy to choose a sample and measurement.</translation>
        </message>
        <message>
            <source>更新数据比较</source>
            <translation>Updated data comparison</translation>
        </message>
        <message>
            <source>载入扫描 %1</source>
            <translation>Loaded scan %1</translation>
        </message>
        <message>
            <source>项目另存为…</source>
            <translation>Save project as…</translation>
        </message>
        <message>
            <source>项目概览…</source>
            <translation>Project overview…</translation>
        </message>
        <message>
            <source>项目日志…</source>
            <translation>Project log…</translation>
        </message>
        <message>
            <source>添加样品…</source>
            <translation>Add sample…</translation>
        </message>
        <message>
            <source>导入旧版样品…</source>
            <translation>Import legacy sample…</translation>
        </message>
        <message>
            <source>项目概览</source>
            <translation>Project overview</translation>
        </message>
        <message>
            <source>保存项目中的全部样品、工作区、分析结果、数据比较和日志</source>
            <translation>Save all samples, the workspace, analysis results, spectrum comparisons and log</translation>
        </message>
        <message>
            <source>项目 · %1</source>
            <translation>Project · %1</translation>
        </message>
        <message>
            <source>项目概览 · %1 个样品</source>
            <translation>Project overview · %1 samples</translation>
        </message>
        <message>
            <source>添加样品</source>
            <translation>Add sample</translation>
        </message>
        <message>
            <source>将样品 %1 重命名为 %2</source>
            <translation>Renamed sample %1 to %2</translation>
        </message>
        <message>
            <source>添加样品 %1</source>
            <translation>Added sample %1</translation>
        </message>
        <message>
            <source>切换到样品 %1</source>
            <translation>Switched to sample %1</translation>
        </message>
        <message>
            <source>导入的项目</source>
            <translation>Imported project</translation>
        </message>
        <message>
            <source>导入旧版数据 %1</source>
            <translation>Imported legacy data from %1</translation>
        </message>
        <message>
            <source>已载入旧版数据。保存时将创建 .xri 项目，保留原文件。</source>
            <translation>Legacy data loaded. Saving creates an .xri project and keeps your original files intact.</translation>
        </message>
        <message>
            <source>打开项目 %1</source>
            <translation>Opened project %1</translation>
        </message>
        <message>
            <source>请选择未被原始数据使用的 .xri 项目文件名。</source>
            <translation>Choose an .xri project filename that is not in use by a source data file.</translation>
        </message>
        <message>
            <source>项目另存为</source>
            <translation>Save project as</translation>
        </message>
        <message>
            <source>XRI 项目 (*.xri)</source>
            <translation>XRI projects (*.xri)</translation>
        </message>
        <message>
            <source>已保存项目 %1 · %2 个样品</source>
            <translation>Saved project %1 · %2 samples</translation>
        </message>
        <message>
            <source>是否保存项目「%1」的修改？项目包含全部 %2 个样品及分析状态。</source>
            <translation>Save changes to project “%1”? It contains all %2 samples and their analysis state.</translation>
        </message>
        <message>
            <source>谱学 · %1</source>
            <translation>Spectroscopy · %1</translation>
        </message>
        <message>
            <source>成像 · %1</source>
            <translation>Imaging · %1</translation>
        </message>
        <message>
            <source>保存整个项目  (Ctrl+S)</source>
            <translation>Save entire project  (Ctrl+S)</translation>
        </message>
        <message>
            <source>工作区 · %1</source>
            <translation>Workspace · %1</translation>
        </message>
        <message>
            <source>重命名当前样品…</source>
            <translation>Rename current sample…</translation>
        </message>
        <message>
            <source>切换样品</source>
            <translation>Switch sample</translation>
        </message>
        <message>
            <source>保存所有样品和工作区中的数据比较</source>
            <translation>Save each sample and the workspace comparison</translation>
        </message>
        <message>
            <source>保存当前样品和数据比较</source>
            <translation>Save the current sample and comparison</translation>
        </message>
        <message>
            <source>%1 个样品</source>
            <translation>Samples: %1</translation>
        </message>
        <message>
            <source>新建样品</source>
            <translation>New sample</translation>
        </message>
        <message>
            <source>重命名当前样品</source>
            <translation>Rename current sample</translation>
        </message>
        <message>
            <source>样品 %1</source>
            <translation>Sample %1</translation>
        </message>
        <message>
            <source>样品名称</source>
            <translation>Sample name</translation>
        </message>
        <message>
            <source>请填写一个未被使用的样品名称。</source>
            <translation>Enter an unused sample name.</translation>
        </message>
        <message>
            <source>添加已有样品</source>
            <translation>Add existing sample</translation>
        </message>
        <message>
            <source>XRI 样品 (*.sample.json);;JSON (*.json)</source>
            <translation>XRI sample (*.sample.json);;JSON (*.json)</translation>
        </message>
        <message>
            <source>请选择单个样品文件。</source>
            <translation>Choose a single sample file.</translation>
        </message>
        <message>
            <source>请等待当前处理完成再切换样品或保存。</source>
            <translation>Wait for processing to finish before switching samples or saving.</translation>
        </message>
        <message>
            <source>该样品已存在或名称无效。请使用不同的样品名称。</source>
            <translation>The sample already exists or the name is invalid. Choose another name.</translation>
        </message>
        <message>
            <source>请选择有效的样品。</source>
            <translation>Select a valid sample.</translation>
        </message>
        <message>
            <source>打开样品或工作区</source>
            <translation>Open sample or workspace</translation>
        </message>
        <message>
            <source>已从旧工作区载入扫描。保存时将新建样品文件，保留原工作区。</source>
            <translation>Loaded scans from a legacy workspace. Saving creates a new sample file and preserves the original workspace.</translation>
        </message>
        <message>
            <source>请选择未被原始数据使用的 JSON 文件名。</source>
            <translation>Choose a JSON file name that is not used by the source data.</translation>
        </message>
        <message>
            <source>已保存，无法记住工作区目录</source>
            <translation>Saved, but the workspace directory could not be remembered</translation>
        </message>
        <message>
            <source>XRI 工作区 (*.workspace.json)</source>
            <translation>XRI workspace (*.workspace.json)</translation>
        </message>
        <message>
            <source>XRI 样品 (*.sample.json)</source>
            <translation>XRI sample (*.sample.json)</translation>
        </message>
        <message>
            <source>已另存当前样品：%1</source>
            <translation>Saved a separate copy of the sample to %1</translation>
        </message>
        <message>
            <source>已保存：%1</source>
            <translation>Saved to %1</translation>
        </message>
        <message>
            <source>保存修改</source>
            <translation>Save changes</translation>
        </message>
        <message>
            <source>是否保存工作区中的样品和数据比较？</source>
            <translation>Save the samples and comparison in this workspace?</translation>
        </message>
        <message>
            <source>是否保存样品「%1」及数据比较？</source>
            <translation>Save sample “%1” and its comparison?</translation>
        </message>
        <message>
            <source>请等待当前比较完成，再从样品中选择已保存的谱线。</source>
            <translation>Wait for the current comparison to finish, then select the saved spectrum from the sample browser.</translation>
        </message>
        <message>
            <source>将本页参数单独导出为配置文件</source>
            <translation>Export this page’s parameters to a separate configuration file</translation>
        </message>
        <message>
            <source>保存当前样品和工作区  (Ctrl+S)</source>
            <translation>Save current sample and workspace  (Ctrl+S)</translation>
        </message>
        <message>
            <source>指定工作区目录…</source>
            <translation>Set workspace directory…</translation>
        </message>
        <message>
            <source>XRI 样品和工作区 (*.sample.json *.workspace.json);;JSON (*.json)</source>
            <translation>XRI samples and workspaces (*.sample.json *.workspace.json);;JSON (*.json)</translation>
        </message>
        <message>
            <source>打开样品</source>
            <translation>Open sample</translation>
        </message>
        <message>
            <source>保存样品</source>
            <translation>Save sample</translation>
        </message>
        <message>
            <source>导出配置…</source>
            <translation>Export configuration…</translation>
        </message>
        <message>
            <source>导出配置</source>
            <translation>Export configuration</translation>
        </message>
        <message>
            <source>样品 1</source>
            <translation>Sample 1</translation>
        </message>
        <message>
            <source>样品</source>
            <translation>Sample</translation>
        </message>
        <message>
            <source>当前样品</source>
            <translation>Current sample</translation>
        </message>
        <message>
            <source>新建样品…</source>
            <translation>New sample…</translation>
        </message>
        <message>
            <source>另存当前样品…</source>
            <translation>Save current sample as…</translation>
        </message>
        <message>
            <source>打开样品或工作区…</source>
            <translation>Open sample or workspace…</translation>
        </message>
        <message>
            <source>添加已有样品…</source>
            <translation>Add existing sample…</translation>
        </message>
        <message>
            <source>保存</source>
            <translation>Save</translation>
        </message>
        <message><source>工具(&amp;T)</source><translation>&amp;Tools</translation></message>
        <message><source>数据比较</source><translation>Data Comparison</translation></message>
        <message><source>在主窗口中导入、归一化和比较谱线</source><translation>Import, normalize and compare spectra in the main window</translation></message>
        <message><source>分析(&amp;A)</source><translation>&amp;Analysis</translation></message>
        <message><source>谱学</source><translation>Spectroscopy</translation></message>
        <message><source>成像</source><translation>Imaging</translation></message>
        <message><source>IXS 衬度分析</source><translation>IXS Contrast Analysis</translation></message>
        <message><source>从数据库导入…</source><translation>Import from Database…</translation></message>
        <message><source>导出副本…</source><translation>Export Copy…</translation></message>
        <message><source>自动识别 ROI</source><translation>Detect ROIs</translation></message>
        <message><source>转换旧版 ROI…</source><translation>Convert Legacy ROIs…</translation></message>
        <message><source>导出旧版 ROI…</source><translation>Export Legacy ROIs…</translation></message>
        <message><source>文件清单</source><translation>File List</translation></message>
        <message><source>重置视图</source><translation>Reset View</translation></message>
        <message><source>切片统计</source><translation>Slice Statistics</translation></message>
        <message><source>添加本地文件…</source><translation>Add Local Files…</translation></message>
        <message><source>添加数据库文件…</source><translation>Add Database Files…</translation></message>
        <message><source>工作区…</source><translation>Workspace…</translation></message>
        <message><source>恢复工作区…</source><translation>Restore Workspace…</translation></message>
        <message><source>恢复工作区</source><translation>Restore Workspace</translation></message>
        <message><source>保存工作区…</source><translation>Save Workspace…</translation></message>
        <message><source>保存工作区</source><translation>Save Workspace</translation></message>
        <message><source>XRI 工作区 (*.workspace.json *.json)</source><translation>XRI Workspace (*.workspace.json *.json)</translation></message>
        <message><source>请选择扩展名为 .json 的文件名。</source><translation>Choose a file name ending in .json.</translation></message>
        <message><source>工作区 JSON 不能覆盖已导入的数据文件。</source><translation>The workspace JSON cannot overwrite an imported data file.</translation></message>
        <message><source>无法保存工作区。</source><translation>Could not save the workspace.</translation></message>
        <message><source>请选择由 XRI 保存的工作区 JSON。</source><translation>Select a workspace JSON saved by XRI.</translation></message>
        <message><source>此工作区 JSON 版本不受支持。</source><translation>This workspace JSON version is unsupported.</translation></message>
        <message><source>工作区文件清单无效。</source><translation>The workspace file list is invalid.</translation></message>
        <message><source>无法恢复工作区目录 %1。</source><translation>Could not restore the workspace directory %1.</translation></message>
        <message><source>无法恢复工作区。</source><translation>Could not restore the workspace.</translation></message>
        <message><source>导入(&amp;O)…</source><translation>&amp;Import…</translation></message>
        <message><source>数据库…</source><translation>Database…</translation></message>
        <message><source>本地…</source><translation>Local…</translation></message>
        <message><source>导出…</source><translation>Export…</translation></message>
        <message><source>停止导出</source><translation>Stop Export</translation></message>
        <message><source>关闭全部</source><translation>Close All</translation></message>
        <message><source>手动</source><translation>Manual</translation></message>
        <message><source>自动</source><translation>Auto</translation></message>
        <message><source>转换</source><translation>Convert</translation></message>
        <message><source>打开</source><translation>Open</translation></message>
        <message><source>关于</source><translation>About</translation></message>
        <message><source>清单</source><translation>File List</translation></message>
        <message><source>已导入文件（%1）</source><translation>Imported files (%1)</translation></message>
        <message><source>筛选</source><translation>Filter</translation></message>
        <message><source>筛选已展开节点</source><translation>Filter expanded nodes</translation></message>
        <message><source>对数</source><translation>Log</translation></message>
        <message><source>等比</source><translation>Equal Scale</translation></message>
        <message><source>复位</source><translation>Reset</translation></message>
        <message><source>图形</source><translation>Plot</translation></message>
        <message><source>表格</source><translation>Table</translation></message>
        <message><source>详情</source><translation>Details</translation></message>
        <message><source>统计</source><translation>Stats</translation></message>
        <message><source>采样预览</source><translation>Sampled Preview</translation></message>
        <message><source>统计仅包含预览中的采样点</source><translation>Statistics cover only the samples shown in the preview</translation></message>
        <message><source>帧</source><translation>Frame</translation></message>
        <message><source>首个固定维度的索引</source><translation>Index along the first fixed dimension</translation></message>
        <message><source>返回</source><translation>Back</translation></message>
        <message><source>移除</source><translation>Remove</translation></message>
        <message><source>导入</source><translation>Import</translation></message>
        <message><source>导出</source><translation>Export</translation></message>
        <message><source>确认</source><translation>Confirm</translation></message>
        <message><source>确定</source><translation>OK</translation></message>
        <message><source>警告</source><translation>Warning</translation></message>
        <message><source>报错</source><translation>Error</translation></message>
        <message><source>导出完成</source><translation>Export complete</translation></message>
        <message><source>%1 个文件未能打开。</source><translation>%1 files could not be opened.</translation></message>
        <message><source>导出失败。&#10;%1</source><translation>Export failed.&#10;%1</translation></message>
        <message><source>无法设置工作区。&#10;%1</source><translation>Could not set the workspace.&#10;%1</translation></message>
        <message><source>无法展开文件结构。&#10;%1</source><translation>Could not expand the file structure.&#10;%1</translation></message>
        <message><source>无法打开文件。&#10;%1</source><translation>Could not open the file.&#10;%1</translation></message>
        <message><source>无法读取数据集。&#10;%1</source><translation>Could not read the dataset.&#10;%1</translation></message>
        <message><source>无法预览切片。&#10;%1</source><translation>Could not preview the slice.&#10;%1</translation></message>
        <message><source>ROI 转换失败。&#10;%1</source><translation>ROI conversion failed.&#10;%1</translation></message>
        <message><source>ROI 导出失败。&#10;%1</source><translation>ROI export failed.&#10;%1</translation></message>
        <message><source>文件：%1</source><translation>File: %1</translation></message>
        <message><source>路径：%1</source><translation>Path: %1</translation></message>
        <message><source>格式：%1</source><translation>Format: %1</translation></message>
        <message><source>类型：%1</source><translation>Type: %1</translation></message>
        <message><source>尺寸：%1</source><translation>Shape: %1</translation></message>
        <message><source>%1 · %2 × %3&#10;最小值 %4&#10;最大值 %5&#10;平均值 %6&#10;总和 %7&#10;有限值 %8 / %9</source><translation>%1 · %2 × %3&#10;Minimum %4&#10;Maximum %5&#10;Mean %6&#10;Sum %7&#10;Finite values %8 / %9</translation></message>
        <message>
            <source>文本式ROI转换</source>
            <translation>Convert Text ROIs</translation>
        </message>
        <message>
            <source>JSON 转旧版 ROI 文本</source>
            <translation>Export JSON as Legacy ROI Text</translation>
        </message>
        <message>
            <source>选择 ROI JSON 方案</source>
            <translation>Select an ROI JSON Scheme</translation>
        </message>
        <message>
            <source>XRI ROI (*.roi.json *.json)</source>
            <translation>XRI ROI (*.roi.json *.json)</translation>
        </message>
        <message>
            <source>旧版 TXT 只能保存矩形。%1 个有效 ROI 将使用外接矩形，处理时会包含矩形内的额外像素。</source>
            <translation>Legacy TXT supports rectangular ROIs. Exporting %1 valid ROIs as bounding rectangles will include additional pixels in processing.</translation>
        </message>
        <message>
            <source>导出外接矩形</source>
            <translation>Export Bounding Rectangles</translation>
        </message>
        <message>
            <source>选择旧版 ROI 的输出目录</source>
            <translation>Select an Output Directory for Legacy ROIs</translation>
        </message>
        <message>
            <source>无法创建旧版 ROI 输出目录 %1。</source>
            <translation>Cannot create legacy ROI output directory %1.</translation>
        </message>
        <message>
            <source>已保存旧版 ROI 表。
%1
%2</source>
            <translation>Saved the legacy ROI tables.
%1
%2</translation>
        </message>
        <message>
            <source>选择一个或多个文本 ROI 表</source>
            <translation>Select one or more text ROI tables</translation>
        </message>
        <message>
            <source>文本 ROI (*.txt *.tsv)</source>
            <translation>Text ROI (*.txt *.tsv)</translation>
        </message>
        <message>
            <source>已保存 ROI 配置 %1
有效 %2 个，失效 %3 个。
LAMBDA %4×%5，MINIPIX %6×%7</source>
            <translation>Saved ROI configuration %1
%2 valid and %3 invalid crystals.
LAMBDA %4×%5, MINIPIX %6×%7</translation>
        </message>
        <message>
            <source>%v / %m 个文件</source>
            <translation>%v / %m files</translation>
        </message>
        <message>
            <source>正在导入 %1</source>
            <translation>Importing %1</translation>
        </message>
        <message>
            <source>已处理 %1 个文件</source>
            <translation>Processed %1 files</translation>
        </message>
        <message>
            <source>从数据库导入HDF5文件</source>
            <translation>Import HDF5 Files from Database</translation>
        </message>
        <message>
            <source>选择数据库目录</source>
            <translation>Select Database Folder</translation>
        </message>
        <message>
            <source>正在搜索目录及其子目录…</source>
            <translation>Searching the folder and its subfolders…</translation>
        </message>
        <message>
            <source>相对目录</source>
            <translation>Relative folder</translation>
        </message>
        <message>
            <source>文件名</source>
            <translation>File name</translation>
        </message>
        <message>
            <source>确认选择</source>
            <translation>Confirm Selection</translation>
        </message>
        <message>
            <source>选择数据库文件</source>
            <translation>Select Database Files</translation>
        </message>
        <message>
            <source>正在导入数据</source>
            <translation>Importing Data</translation>
        </message>
        <message>
            <source>找到 %1 个文件 · Ctrl 点选，Shift 连选</source>
            <translation>Found %1 files · Ctrl-click to select individually, Shift-click to select a range</translation>
        </message>
        <message>
            <source>此目录及其子目录没有找到 HDF5 或 NeXus 文件。</source>
            <translation>No HDF5 or NeXus files found in this folder or its subfolders.</translation>
        </message>
        <message>
            <source>指定工作区…</source>
            <translation>Set Workspace…</translation>
        </message>
        <message>
            <source>指定工作区</source>
            <translation>Set Workspace</translation>
        </message>
        <message>
            <source>当前工作区 %1</source>
            <translation>Current workspace %1</translation>
        </message>
        <message>
            <source>XRI — 非共振非弹性散射成像数据处理工具</source>
            <translation>XRI — Nonresonant Inelastic Scattering Imaging and Analysis</translation>
        </message>
        <message>
            <source>HDF5 文件副本已导出</source>
            <translation>HDF5 file copy exported</translation>
        </message>
        <message>
            <source>文件(&amp;F)</source>
            <translation>&amp;File</translation>
        </message>
        <message>
            <source>导入 HDF5 文件(&amp;O)…</source>
            <translation>&amp;Open HDF5 Files…</translation>
        </message>
        <message>
            <source>导入 HDF5 / NeXus 文件（可多选）</source>
            <translation>Open HDF5 / NeXus files (multiple selection)</translation>
        </message>
        <message>
            <source>加载数据</source>
            <translation>Load Data</translation>
        </message>
        <message>
            <source>从数据库添加…</source>
            <translation>Add from Database…</translation>
        </message>
        <message>
            <source>待导入文件（%1）</source>
            <translation>Files to Import (%1)</translation>
        </message>
        <message>
            <source>取消</source>
            <translation>Cancel</translation>
        </message>
        <message>
            <source>确认导入</source>
            <translation>Confirm Import</translation>
        </message>
        <message>
            <source>完整路径</source>
            <translation>Full Path</translation>
        </message>
        <message>
            <source>移除所选文件</source>
            <translation>Remove Selected Files</translation>
        </message>
        <message>
            <source>已导入文件…</source>
            <translation>Imported Files…</translation>
        </message>
        <message>
            <source>已导入文件</source>
            <translation>Imported Files</translation>
        </message>
        <message>
            <source>关闭</source>
            <translation>Close</translation>
        </message>
        <message>
            <source>导出当前文件副本…</source>
            <translation>Export a Copy of the Current File…</translation>
        </message>
        <message>
            <source>导出完整 HDF5 / NeXus 文件副本</source>
            <translation>Export a full copy of the HDF5 / NeXus file</translation>
        </message>
        <message>
            <source>取消文件导出</source>
            <translation>Cancel File Export</translation>
        </message>
        <message>
            <source>关闭当前文件</source>
            <translation>Close Current File</translation>
        </message>
        <message>
            <source>关闭全部文件</source>
            <translation>Close All Files</translation>
        </message>
        <message>
            <source>退出(&amp;X)</source>
            <translation>E&amp;xit</translation>
        </message>
        <message>
            <source>图像 / 曲线</source>
            <translation>Image / Plot</translation>
        </message>
        <message>
            <source>数据表</source>
            <translation>Data Table</translation>
        </message>
        <message>
            <source>文本 / 元数据</source>
            <translation>Text / Metadata</translation>
        </message>
        <message>
            <source>复位图表</source>
            <translation>Reset Plot</translation>
        </message>
        <message>
            <source>ROI(&amp;R)</source>
            <translation>&amp;ROI</translation>
        </message>
        <message>
            <source>手动选取 ROI</source>
            <translation>Manual ROI</translation>
        </message>
        <message>
            <source>自动选取 ROI</source>
            <translation>Automatic ROI</translation>
        </message>
        <message>
            <source>谱学(&amp;S)</source>
            <translation>&amp;Spectroscopy</translation>
        </message>
        <message>
            <source>打开谱学处理工作区</source>
            <translation>Open Spectroscopy Workspace</translation>
        </message>
        <message>
            <source>成像(&amp;I)</source>
            <translation>&amp;Imaging</translation>
        </message>
        <message>
            <source>打开成像处理工作区</source>
            <translation>Open Imaging Workspace</translation>
        </message>
        <message>
            <source>IXS衬度成像(&amp;O)</source>
            <translation>IXS C&amp;ontrast Imaging</translation>
        </message>
        <message>
            <source>打开四维衬度工作区</source>
            <translation>Open 4D Contrast Workspace</translation>
        </message>
        <message>
            <source>语言(&amp;L)</source>
            <translation>&amp;Language</translation>
        </message>
        <message>
            <source>简体中文</source>
            <translation>简体中文</translation>
        </message>
        <message>
            <source>语言</source>
            <translation>Language</translation>
        </message>
        <message>
            <source>无法保存语言设置。</source>
            <translation>Could not save the language setting.</translation>
        </message>
        <message>
            <source>请等待当前任务结束后再切换语言。</source>
            <translation>Wait for the current task to finish before changing the language.</translation>
        </message>
        <message>
            <source>无法重新启动 XRI。</source>
            <translation>Could not restart XRI.</translation>
        </message>
        <message>
            <source>帮助(&amp;H)</source>
            <translation>&amp;Help</translation>
        </message>
        <message>
            <source>关于 XRI</source>
            <translation>About XRI</translation>
        </message>
        <message>
            <source>&lt;h3&gt;XRI %1&lt;/h3&gt;&lt;p&gt;非弹性非共振数据处理工具&lt;/p&gt;&lt;p&gt;用于同步辐射 HDF5 / NeXus 数据浏览、分析晶体 ROI 选取、谱学处理、三维成像与四维衬度分析。&lt;/p&gt;&lt;p&gt;作者：Hu Shiqi&lt;br&gt;邮箱：&lt;a href="mailto:husq@ihep.ac.cn"&gt;husq@ihep.ac.cn&lt;/a&gt;&lt;br&gt;Copyright &amp;copy; 2026 Hu Shiqi&lt;/p&gt;&lt;p&gt;本项目源代码采用 &lt;a href="https://opensource.org/license/mit"&gt;MIT 开源协议&lt;/a&gt;发布。&lt;br&gt;第三方组件遵循各自许可证，详见随附的 THIRD_PARTY.md。&lt;/p&gt;&lt;p&gt;源代码：&lt;a href="https://github.com/HCarrots/XRItools"&gt;HCarrots/XRItools&lt;/a&gt;&lt;/p&gt;</source>
            <translation>&lt;h3&gt;XRI %1&lt;/h3&gt;&lt;p&gt;Nonresonant inelastic scattering analysis&lt;/p&gt;&lt;p&gt;Browse synchrotron HDF5 / NeXus data, select analyzer-crystal ROIs, process spectra, reconstruct 3D images, and analyze 4D contrast.&lt;/p&gt;&lt;p&gt;Author: Hu Shiqi&lt;br&gt;Email: &lt;a href="mailto:husq@ihep.ac.cn"&gt;husq@ihep.ac.cn&lt;/a&gt;&lt;br&gt;Copyright &amp;copy; 2026 Hu Shiqi&lt;/p&gt;&lt;p&gt;Source code is released under the &lt;a href="https://opensource.org/license/mit"&gt;MIT license&lt;/a&gt;.&lt;br&gt;See THIRD_PARTY.md for third-party licenses.&lt;/p&gt;&lt;p&gt;Source: &lt;a href="https://github.com/HCarrots/XRItools"&gt;HCarrots/XRItools&lt;/a&gt;&lt;/p&gt;</translation>
        </message>
        <message>
            <source>文件列表与结构</source>
            <translation>File List and Structure</translation>
        </message>
        <message>
            <source>筛选已展开节点…</source>
            <translation>Filter expanded nodes…</translation>
        </message>
        <message>
            <source>名称</source>
            <translation>Name</translation>
        </message>
        <message>
            <source>维度</source>
            <translation>Dimensions</translation>
        </message>
        <message>
            <source>双击组以展开 · 选择数据集以预览</source>
            <translation>Double-click groups to expand · Select a dataset to preview</translation>
        </message>
        <message>
            <source>当前文件</source>
            <translation>Current file</translation>
        </message>
        <message>
            <source>未选择数据集</source>
            <translation>No dataset selected</translation>
        </message>
        <message>
            <source>支持标量、字符串、一维信号和多维探测器数据</source>
            <translation>Supports scalars, strings, 1D signals, and multidimensional detector data</translation>
        </message>
        <message>
            <source>X 轴</source>
            <translation>X axis</translation>
        </message>
        <message>
            <source>Y 轴</source>
            <translation>Y axis</translation>
        </message>
        <message>
            <source>灰度</source>
            <translation>Grayscale</translation>
        </message>
        <message>
            <source>符号保留的 log(1+|值|)，支持零及负数</source>
            <translation>Sign-preserving log(1 + |value|) supports zero and negative values</translation>
        </message>
        <message>
            <source>等比例</source>
            <translation>Lock aspect ratio</translation>
        </message>
        <message>
            <source>播放</source>
            <translation>Play</translation>
        </message>
        <message>
            <source>帧 / 首个固定维度</source>
            <translation>Frame / First fixed dimension</translation>
        </message>
        <message>
            <source>返回数据浏览器</source>
            <translation>Return to Data Browser</translation>
        </message>
        <message>
            <source>暂停</source>
            <translation>Pause</translation>
        </message>
        <message>
            <source>文件导出 %p%</source>
            <translation>File export %p%</translation>
        </message>
        <message>
            <source>只读 · HDF5 / NeXus</source>
            <translation>Read-only · HDF5 / NeXus</translation>
        </message>
        <message>
            <source>就绪</source>
            <translation>Ready</translation>
        </message>
        <message>
            <source>%1 — XRI</source>
            <translation>%1 — XRI</translation>
        </message>
        <message>
            <source>] — XRI</source>
            <translation>] — XRI</translation>
        </message>
        <message>
            <source>谱学 · scan → 弹性标定 → XRS 提取 → 叠加与保存</source>
            <translation>Spectroscopy · scan → Elastic calibration → XRS extraction → Combine and save</translation>
        </message>
        <message>
            <source>成像 · grid_scan → 输入检查 → 三维重建 → 结果与诊断</source>
            <translation>Imaging · grid_scan → Input checks → 3D reconstruction → Results and diagnostics</translation>
        </message>
        <message>
            <source>IXS衬度成像 · 三维差值与四维体素谱</source>
            <translation>IXS Contrast Imaging · 3D difference and 4D voxel spectra</translation>
        </message>
        <message>
            <source>请先为当前处理步骤选择有效的数据文件。</source>
            <translation>Select a valid data file for this step.</translation>
        </message>
        <message>
            <source>ROI</source>
            <translation>Shared ROI</translation>
        </message>
        <message>
            <source>ROI · 75 个分析晶体 — %1</source>
            <translation>Shared ROI · 75 analyzer crystals — %1</translation>
        </message>
        <message>
            <source>已达到 32 层浏览深度，避免循环链接。</source>
            <translation>Browsing stopped at 32 levels to avoid cyclic links.</translation>
        </message>
        <message>
            <source>打开失败</source>
            <translation>Could not open</translation>
        </message>
        <message>
            <source>scan · 一维扫描</source>
            <translation>scan · One-dimensional scan</translation>
        </message>
        <message>
            <source>grid_scan · 网格扫描</source>
            <translation>grid_scan · Grid scan</translation>
        </message>
        <message>
            <source>通用 HDF5 / NeXus</source>
            <translation>Generic HDF5 / NeXus</translation>
        </message>
        <message>
            <source>共 %1 个文件</source>
            <translation>%1 files</translation>
        </message>
        <message>
            <source>通过“文件 → 导入 HDF5 文件”添加一个或多个文件</source>
            <translation>Use File → Open HDF5 Files to add one or more files</translation>
        </message>
        <message>
            <source>导出路径不能是任何已导入的原始文件，请选择新文件名。</source>
            <translation>The export path matches an open source file. Choose a new filename.</translation>
        </message>
        <message>
            <source>文件导出已取消。</source>
            <translation>File export canceled.</translation>
        </message>
        <message>
            <source>源文件读取中断，导出未完成。</source>
            <translation>Reading the source file was interrupted. Export did not finish.</translation>
        </message>
        <message>
            <source>源文件大小在导出期间发生变化，请等待采集完成后重试。</source>
            <translation>The source file size changed during export. Wait for acquisition to finish and try again.</translation>
        </message>
        <message>
            <source>无 · 一维曲线</source>
            <translation>None · 1D plot</translation>
        </message>
        <message>
            <source>正在读取切片…</source>
            <translation>Reading slice…</translation>
        </message>
        <message>
            <source>读取失败：</source>
            <translation>Read failed:</translation>
        </message>
        <message>
            <source>文本预览已加载</source>
            <translation>Text preview loaded</translation>
        </message>
        <message>
            <source>步进采样预览</source>
            <translation>Strided sample preview</translation>
        </message>
        <message>
            <source>完整切片</source>
            <translation>Full slice</translation>
        </message>
        <message>
            <source>切片已加载 · 滚轮缩放，双击复位</source>
            <translation>Slice loaded · Scroll to zoom · Double-click to reset</translation>
        </message>
        <message>
            <source>批量导入…</source>
            <translation>Batch import…</translation>
        </message>
        <message>
            <source>操作与快捷键…</source>
            <translation>Controls and shortcuts…</translation>
        </message>
        <message>
            <source>同一通道</source>
            <translation>Link channel</translation>
        </message>
        <message>
            <source>切换文件时保持数据集、坐标轴、帧和视图类型。超过范围的索引取末帧。</source>
            <translation>Keep the dataset, axes, frame and display mode across files. Out-of-range indices use the last frame.</translation>
        </message>
        <message>
            <source>上一个文件</source>
            <translation>Previous file</translation>
        </message>
        <message>
            <source>下一个文件</source>
            <translation>Next file</translation>
        </message>
        <message>
            <source>筛选已加载的节点</source>
            <translation>Filter loaded nodes</translation>
        </message>
        <message>
            <source>已加载的节点中没有匹配项。</source>
            <translation>No matches among loaded nodes.</translation>
        </message>
        <message>
            <source>在谱学列表中定位此扫描</source>
            <translation>Locate scan in spectroscopy</translation>
        </message>
        <message>
            <source>复制节点路径</source>
            <translation>Copy node path</translation>
        </message>
        <message>
            <source>复制文件路径</source>
            <translation>Copy file path</translation>
        </message>
        <message>
            <source>交换 X 和 Y 轴</source>
            <translation>Swap X and Y axes</translation>
        </message>
        <message>
            <source>色表</source>
            <translation>Color map</translation>
        </message>
        <message>
            <source>曲线样式</source>
            <translation>Curve style</translation>
        </message>
        <message>
            <source>连线</source>
            <translation>Line</translation>
        </message>
        <message>
            <source>散点</source>
            <translation>Points</translation>
        </message>
        <message>
            <source>双击数值返回图形并标出该采样点。</source>
            <translation>Double-click a value to mark it on the plot.</translation>
        </message>
        <message>
            <source>Ctrl 单击查看表格数值，拖动放大，Shift 拖动平移，双击复位。</source>
            <translation>Ctrl+click for the table value. Drag to zoom, Shift+drag to pan, double-click to reset.</translation>
        </message>
        <message>
            <source>选中值 %1    双击图形清除标记并复位。</source>
            <translation>Value %1    Double-click the plot to clear the marker and reset.</translation>
        </message>
        <message>
            <source>复制选区 (Ctrl+C)，右键可选附带行列索引。</source>
            <translation>Copy selection (Ctrl+C). Right-click the table to include headers.</translation>
        </message>
        <message>
            <source>切片维度</source>
            <translation>Slice dimension</translation>
        </message>
        <message>
            <source>选择滑块控制的维度，其他索引保持不变</source>
            <translation>Choose which dimension the slider controls. Other indices stay fixed.</translation>
        </message>
        <message>
            <source>上一帧</source>
            <translation>Previous frame</translation>
        </message>
        <message>
            <source>下一帧</source>
            <translation>Next frame</translation>
        </message>
        <message>
            <source>最大索引，从 0 开始</source>
            <translation>Last index, starting at zero</translation>
        </message>
        <message>
            <source>固定色标</source>
            <translation>Lock scale</translation>
        </message>
        <message>
            <source>用当前帧的最小值和最大值对比后续帧。超出范围的颜色饱和，原始数值不变。</source>
            <translation>Compare frames using this frame’s minimum and maximum. Colors saturate outside that range. Data values stay unchanged.</translation>
        </message>
        <message>
            <source>数据浏览</source>
            <translation>Data browser</translation>
        </message>
        <message>
            <source>批量导入</source>
            <translation>Batch import</translation>
        </message>
        <message>
            <source>恢复</source>
            <translation>Restore</translation>
        </message>
        <message>
            <source>手动 ROI</source>
            <translation>Manual ROI</translation>
        </message>
        <message>
            <source>自动 ROI</source>
            <translation>Auto ROI</translation>
        </message>
        <message>
            <source>输出目录</source>
            <translation>Output folder</translation>
        </message>
        <message>
            <source>文件树</source>
            <translation>File tree</translation>
        </message>
        <message>
            <source>显示或隐藏文件树</source>
            <translation>Show or hide the file tree</translation>
        </message>
        <message>
            <source>打开 HDF5 / NeXus 数据</source>
            <translation>Open HDF5 / NeXus data</translation>
        </message>
        <message>
            <source>拖入扫描文件，或从磁盘、数据库和已有工作区开始。</source>
            <translation>Drop scans here, import local or database files, or restore a workspace.</translation>
        </message>
        <message>
            <source>本地文件…</source>
            <translation>Local files…</translation>
        </message>
        <message>
            <source>数据集</source>
            <translation>Dataset</translation>
        </message>
        <message>
            <source>输入数据集路径，按 Enter 跳转</source>
            <translation>Enter a dataset path and press Enter</translation>
        </message>
        <message>
            <source>数据集路径</source>
            <translation>Dataset path</translation>
        </message>
        <message>
            <source>能量</source>
            <translation>Energy</translation>
        </message>
        <message>
            <source>能量回读值</source>
            <translation>Energy readback</translation>
        </message>
        <message>
            <source>能量设定值</source>
            <translation>Energy setpoint</translation>
        </message>
        <message>
            <source>优先显示回读值。下拉菜单可指定回读、设定或原始能量通道。</source>
            <translation>Prefer readback. Use the menu to specify readback, setpoint or the original energy channel.</translation>
        </message>
        <message>
            <source>能量 · 设定</source>
            <translation>Setpoint</translation>
        </message>
        <message>
            <source>能量 · 回读</source>
            <translation>Readback</translation>
        </message>
        <message>
            <source>正在定位 %1</source>
            <translation>Locating %1</translation>
        </message>
        <message>
            <source>当前文件中未找到 %1</source>
            <translation>No such path in this file — %1</translation>
        </message>
        <message>
            <source>%1 点</source>
            <translation>%1 points</translation>
        </message>
        <message>
            <source>%1    最小 %2    最大 %3    平均 %4    总和 %5</source>
            <translation>%1    Min %2    Max %3    Mean %4    Sum %5</translation>
        </message>
        <message>
            <source>展开左侧文件树，或单击上方通道查看数据。可在路径栏输入完整路径并按 Enter。</source>
            <translation>Expand the file tree or select a channel above. To jump directly to a dataset, enter its path and press Enter.</translation>
        </message>
        <message>
            <source>保存通用 ROI · %1</source>
            <translation>Saved shared ROI · %1</translation>
        </message>
        <message>
            <source>请等待谱学计算完成，再载入 ROI。</source>
            <translation>Wait for spectroscopy to finish before loading the ROI.</translation>
        </message>
        <message>
            <source>谱学载入通用 ROI · %1</source>
            <translation>Loaded shared ROI in spectroscopy · %1</translation>
        </message>
        <message>
            <source>取消并返回单帧</source>
            <translation>Cancel and return to single frame</translation>
        </message>
        <message>
            <source>单帧</source>
            <translation>Single</translation>
        </message>
        <message>
            <source>返回上次查看的单帧。</source>
            <translation>Return to the previous frame.</translation>
        </message>
        <message>
            <source>Σ 帧求和</source>
            <translation>Σ Sum frames</translation>
        </message>
        <message>
            <source>沿第 0 维逐像素累加原始计数。默认使用全部帧，也可指定首帧和末帧。</source>
            <translation>Sum raw counts at each pixel along dimension 0. Use all frames or specify a range.</translation>
        </message>
        <message>
            <source>从第 0 帧开始编号，含首帧和末帧。</source>
            <translation>Frame numbers start at 0. Both endpoints are included.</translation>
        </message>
        <message>
            <source>首帧</source>
            <translation>First</translation>
        </message>
        <message>
            <source>末帧</source>
            <translation>Last</translation>
        </message>
        <message>
            <source>全部帧</source>
            <translation>All frames</translation>
        </message>
        <message>
            <source>将求和范围恢复为整个扫描。</source>
            <translation>Reset the range to the entire scan.</translation>
        </message>
        <message>
            <source>共 %1 帧</source>
            <translation>Frames · %1</translation>
        </message>
        <message>
            <source>所选范围超出当前扫描，已返回单帧。</source>
            <translation>The range exceeds this scan. Switched to a single frame.</translation>
        </message>
        <message>
            <source>第 %1–%2 帧求和 · 共 %3 帧</source>
            <translation>Sum of frames %1–%2 · %3 total</translation>
        </message>
        <message>
            <source>%1 · 正在累加第 %2–%3 帧</source>
            <translation>%1 · Summing frames %2–%3</translation>
        </message>
        <message>
            <source>正在逐像素累加原始计数…</source>
            <translation>Summing raw counts at each pixel…</translation>
        </message>
        <message>
            <source>去空气散射</source>
            <translation>Remove Air Scattering</translation>
        </message>
        <message>
            <source>按当前测量估计或扣除空气散射，检查参照区和扣前扣后谱线。</source>
            <translation>Estimate or subtract air scattering for the current measurement and review reference regions and spectra.</translation>
        </message>
        <message>
            <source>%1 项测量已启用扣除</source>
            <translation>Measurements with subtraction enabled · %1</translation>
        </message>
        <message>
            <source>从探测器图像估计弥散本底，对照原图、扣除图和光斑增强预览。</source>
            <translation>Estimate a diffuse background and compare raw, corrected and enhanced detector images.</translation>
        </message>
        <message>
            <source>逐晶体谱本底</source>
            <translation>Per-crystal Spectrum Background</translation>
        </message>
        <message>
            <source>导出全场图像 %1</source>
            <translation>Exported full-field images to %1</translation>
        </message>
        <message>
            <source>选择探测器图像</source>
            <translation>Select a detector image</translation>
        </message>
        <message>
            <source>多角度 q 合并</source>
            <translation>Multi-angle q Merge</translation>
        </message>
        <message>
            <source>q 合并</source>
            <translation>q Merge</translation>
        </message>
        <message>
            <source>按 q 合并同一样品不同角度的逐晶体谱，检查重叠和缺测区</source>
            <translation>Merge spectra from the same sample at different angles and inspect q overlaps and gaps</translation>
        </message>
        <message>
            <source>导出 q 合并结果 · %1</source>
            <translation>Exported q merge results · %1</translation>
        </message>
        <message>
            <source>合并谱加入数据比较 · %1</source>
            <translation>Added merged spectrum to Data Comparison · %1</translation>
        </message>
        <message>
            <source>%1 个谱仪状态</source>
            <translation>%1 spectrometer settings</translation>
        </message>
        <message>
            <source>能量检查</source>
            <translation>Energy check</translation>
        </message>
        <message>
            <source>上一处</source>
            <translation>Previous</translation>
        </message>
        <message>
            <source>下一处</source>
            <translation>Next</translation>
        </message>
        <message>
            <source>查看表格</source>
            <translation>View table</translation>
        </message>
        <message>
            <source>查看能量</source>
            <translation>Show energy</translation>
        </message>
        <message>
            <source>自动模式对密集数据和异常能量轴显示散点。连线模式也会在异常步长处断开。</source>
            <translation>Auto shows points for dense data or irregular energies. Lines break at flagged steps.</translation>
        </message>
        <message>
            <source>能量 · %1</source>
            <translation>Energy · %1</translation>
        </message>
        <message>
            <source>    索引 %1 · %2</source>
            <translation>    Index %1 · %2</translation>
        </message>
        <message>
            <source>红色 ▼ 表示重复，橙色 ▲ 表示疑似跳步，紫色方块表示反向或无效。索引从 0 开始，标记落在变化后的帧。非零步长中位数为 %1 eV，大于其 1.5 倍的步长仅作提示。</source>
            <translation>Red ▼ marks repeats, orange ▲ marks possible gaps, and purple squares mark reversed or invalid steps. Indices start at 0 and refer to the later frame. Steps over 1.5 times the median nonzero step of %1 eV are flagged for review.</translation>
        </message>
        <message>
            <source>帧索引（从 0 开始）</source>
            <translation>Frame index (from 0)</translation>
        </message>
        <message>
            <source>能量 / keV</source>
            <translation>Energy / keV</translation>
        </message>
        <message>
            <source>返回图形</source>
            <translation>Back to plot</translation>
        </message>
        <message>
            <source>    索引 %1</source>
            <translation>    Index %1</translation>
        </message>
    </context>
    <context>
        <name>QObject</name>
        <message>
            <source>能区格式为 起点:终点，可用逗号分隔多段。</source>
            <translation>Enter energy ranges as start:end, separated by commas.</translation>
        </message>
        <message>
            <source>参考谱缺少晶体 %1 的匹配谱或有效 q 值。</source>
            <translation>The reference lacks a matching spectrum or valid q for crystal %1.</translation>
        </message>
        <message>
            <source>请填写高 q 残余直线区间和一段连续的参考幅度匹配区间。</source>
            <translation>Enter a high-q residual linear range and one continuous range for reference amplitude matching.</translation>
        </message>
        <message>
            <source>重建结果的晶体标签缺失或重复，无法匹配逐晶体参考谱。</source>
            <translation>Crystal labels are missing or duplicated in the reconstruction. Per-crystal references cannot be matched.</translation>
        </message>
        <message>
            <source>重建结果缺少实际参与求解的晶体信息。</source>
            <translation>The reconstruction does not record which crystals were included in the solve.</translation>
        </message>
        <message>
            <source>原始文件与ROI</source>
            <translation>Source files and shared ROIs</translation>
        </message>
        <message>
            <source>浏览…</source>
            <translation>Browse…</translation>
        </message>
        <message>
            <source>选择%1</source>
            <translation>Select %1</translation>
        </message>
        <message>
            <source>薄膜标定</source>
            <translation>Foil calibration</translation>
        </message>
        <message>
            <source>样品成像</source>
            <translation>Sample imaging</translation>
        </message>
        <message>
            <source>ROI 方案 / TSV</source>
            <translation>ROI scheme / TSV</translation>
        </message>
        <message>
            <source>选取ROI…</source>
            <translation>Select Shared ROIs…</translation>
        </message>
        <message>
            <source>采集与尺度（沿用原成像归一化）</source>
            <translation>Acquisition and scaling (imaging normalization)</translation>
        </message>
        <message>
            <source>探测器</source>
            <translation>Detector</translation>
        </message>
        <message>
            <source>入射监测通道</source>
            <translation>Incident-beam monitor channel</translation>
        </message>
        <message>
            <source>薄膜曝光 / s</source>
            <translation>Foil exposure / s</translation>
        </message>
        <message>
            <source>样品曝光 / s</source>
            <translation>Sample exposure / s</translation>
        </message>
        <message>
            <source>薄膜厚度 / mm</source>
            <translation>Foil thickness / mm</translation>
        </message>
        <message>
            <source>探测器像素间距 / mm</source>
            <translation>Detector pixel pitch / mm</translation>
        </message>
        <message>
            <source>自动（按文件计划）</source>
            <translation>Automatic (from scan plan)</translation>
        </message>
        <message>
            <source>循环顺序（外 → 内）</source>
            <translation>Loop order (outer → inner)</translation>
        </message>
        <message>
            <source>自动</source>
            <translation>Automatic</translation>
        </message>
        <message>
            <source>%1 层帧数（扫描点）</source>
            <translation>%1 loop frame count (scan points)</translation>
        </message>
        <message>
            <source>扫描循环与各层帧数</source>
            <translation>Scan loops and frame counts</translation>
        </message>
        <message>
            <source>每批读取帧数（缓存）</source>
            <translation>Frames per read batch (cache)</translation>
        </message>
        <message>
            <source>采集与物理尺度</source>
            <translation>Acquisition and physical scale</translation>
        </message>
        <message>
            <source>ROI 编号与标签</source>
            <translation>ROI IDs and labels</translation>
        </message>
        <message>
            <source>排除原编号（逗号分隔）</source>
            <translation>Exclude original IDs (comma-separated)</translation>
        </message>
        <message>
            <source>标签修正（JSON）</source>
            <translation>Label overrides (JSON)</translation>
        </message>
        <message>
            <source>高级：ROI 排除与标签修正</source>
            <translation>Advanced: ROI exclusions and label overrides</translation>
        </message>
        <message>
            <source>%1的格式应为 起点:终点，可用逗号分隔多段。</source>
            <translation>Enter %1 as start:end, with multiple ranges separated by commas.</translation>
        </message>
        <message>
            <source>保存谱学结果</source>
            <translation>Save Spectroscopy Results</translation>
        </message>
        <message>
            <source>已导入数据浏览器的文件</source>
            <translation>Files already open in Data Browser</translation>
        </message>
        <message>
            <source>选择磁盘上的其他文件…</source>
            <translation>Choose a different file…</translation>
        </message>
        <message>
            <source>I0 必须为正。</source>
            <translation>I0 must be positive.</translation>
        </message>
        <message>
            <source>手动顺序须与扫描计划一致。</source>
            <translation>The manual order must match the scan plan.</translation>
        </message>
    </context>
    <context>
        <name>RoiDetectionDialog</name>
        <message>
            <source>全部帧叠加</source>
            <translation>Sum all frames</translation>
        </message>
        <message>
            <source>单帧</source>
            <translation>Single frame</translation>
        </message>
        <message>
            <source>当前探测器的识别输入</source>
            <translation>Detection input for this detector</translation>
        </message>
        <message>
            <source>原始计数</source>
            <translation>Raw counts</translation>
        </message>
        <message>
            <source>去空气散射 · 自学习</source>
            <translation>Remove air · Self-trained</translation>
        </message>
        <message>
            <source>去空气散射 · 选训练扫描…</source>
            <translation>Remove air · Select training scan…</translation>
        </message>
        <message>
            <source>选择移动样品训练扫描</source>
            <translation>Select a moving-sample training scan</translation>
        </message>
        <message>
            <source>扫描文件 (*.nxs *.h5 *.hdf5)</source>
            <translation>Scan files (*.nxs *.h5 *.hdf5)</translation>
        </message>
        <message>
            <source>去空气散射 · %1</source>
            <translation>Remove air · %1</translation>
        </message>
        <message>
            <source>只影响当前探测器的下一次识别。机器学习从光斑外估计本底，可另选相同几何的移动样品扫描。</source>
            <translation>Applies to the next run for this detector. Learn from pixels outside the spots, optionally using a moving-sample scan with matching geometry.</translation>
        </message>
        <message>
            <source>%1 · 正在去空气散射并生成掩膜…</source>
            <translation>%1 · Removing air scattering and creating masks…</translation>
        </message>
        <message>
            <source> · 增强定位，净图积分</source>
            <translation> · Enhanced detection, signed net integral</translation>
        </message>
        <message>
            <source> · %1 帧采用训练扫描</source>
            <translation> · Training scan used for %1 frames</translation>
        </message>
        <message>
            <source> · 有疑似截顶</source>
            <translation> · Possible clipping</translation>
        </message>
        <message>
            <source>全图</source>
            <translation>Full image</translation>
        </message>
        <message>
            <source>光斑区域</source>
            <translation>Fit spots</translation>
        </message>
        <message>
            <source>滚轮缩放，拖动平移。点击光斑或编号可定位表格中的测量值。</source>
            <translation>Scroll to zoom and drag to pan. Click a spot or number to select its measurements.</translation>
        </message>
        <message>
            <source>Mask R-CNN · C++ / CPU</source>
            <translation>Mask R-CNN · C++ / CPU</translation>
        </message>
        <message>
            <source>XRI Mask R-CNN (*.safetensors)</source>
            <translation>XRI Mask R-CNN (*.safetensors)</translation>
        </message>
        <message>
            <source>请在识别参数中选择 XRI 的 .safetensors 权重。</source>
            <translation>Select XRI .safetensors weights in Detection Settings.</translation>
        </message>
        <message>
            <source>无法启动 C++ 识别程序。请检查便携包是否解压完整。%1</source>
            <translation>Cannot start the native detector. Check that the entire package was extracted. %1</translation>
        </message>
        <message>
            <source>未找到 XRISpot，请完整解压 C++ 便携包。</source>
            <translation>XRISpot is missing. Extract the complete C++ package.</translation>
        </message>
        <message>
            <source>请检查 C++ 运行库和模型是否完整（退出码 %1）。</source>
            <translation>Check the native runtime and model (exit code %1).</translation>
        </message>
        <message>
            <source>自动识别光斑 ROI</source>
            <translation>Automatic Spot ROI Detection</translation>
        </message>
        <message>
            <source>浏览…</source>
            <translation>Browse…</translation>
        </message>
        <message>
            <source>模型权重</source>
            <translation>Model weights</translation>
        </message>
        <message>
            <source>全部帧求和</source>
            <translation>Sum all frames</translation>
        </message>
        <message>
            <source>帧</source>
            <translation>Frame</translation>
        </message>
        <message>
            <source>置信度</source>
            <translation>Confidence</translation>
        </message>
        <message>
            <source>掩膜阈值</source>
            <translation>Mask threshold</translation>
        </message>
        <message>
            <source>探测器</source>
            <translation>Detector</translation>
        </message>
        <message>
            <source>识别参数</source>
            <translation>Detection Settings</translation>
        </message>
        <message>
            <source>探测器图像</source>
            <translation>Detector Image</translation>
        </message>
        <message>
            <source>识别结果</source>
            <translation>Detection Results</translation>
        </message>
        <message>
            <source>编号</source>
            <translation>ID</translation>
        </message>
        <message>
            <source>X 质心</source>
            <translation>Centroid X</translation>
        </message>
        <message>
            <source>Y 质心</source>
            <translation>Centroid Y</translation>
        </message>
        <message>
            <source>掩膜像素</source>
            <translation>Mask pixels</translation>
        </message>
        <message>
            <source>原始积分</source>
            <translation>Raw integral</translation>
        </message>
        <message>
            <source>净积分</source>
            <translation>Net integral</translation>
        </message>
        <message>
            <source>长轴 / px</source>
            <translation>Major axis / px</translation>
        </message>
        <message>
            <source>短轴 / px</source>
            <translation>Minor axis / px</translation>
        </message>
        <message>
            <source>角度 / °</source>
            <translation>Angle / °</translation>
        </message>
        <message>
            <source>取消识别</source>
            <translation>Cancel Detection</translation>
        </message>
        <message>
            <source>匹配晶体</source>
            <translation>Match Crystals</translation>
        </message>
        <message>
            <source>选择探测器和帧范围后运行识别。</source>
            <translation>Select a detector and frame range, then run detection.</translation>
        </message>
        <message>
            <source>无法建立识别工作目录。</source>
            <translation>Could not create the detection working directory.</translation>
        </message>
        <message>
            <source>识别已取消。</source>
            <translation>Detection canceled.</translation>
        </message>
        <message>
            <source>无法读取识别结果。</source>
            <translation>Could not read detection results.</translation>
        </message>
        <message>
            <source>%1 · %2 · 识别到 %3 个光斑</source>
            <translation>%1 · %2 · %3 spots detected</translation>
        </message>
        <message>
            <source>第 %1 帧</source>
            <translation>Frame %1</translation>
        </message>
        <message>
            <source>JSON (*.json)</source>
            <translation>JSON (*.json)</translation>
        </message>
        <message>
            <source>载入自动识别结果</source>
            <translation>Load Automatic Detection Results</translation>
        </message>
        <message>
            <source>无法读取识别结果。%1</source>
            <translation>Could not read detection results. %1</translation>
        </message>
        <message>
            <source>返回识别结果</source>
            <translation>Back to Detection Results</translation>
        </message>
        <message>
            <source>选择此处的光斑</source>
            <translation>Choose a Spot at This Pixel</translation>
        </message>
        <message>
            <source>晶体</source>
            <translation>Crystal</translation>
        </message>
        <message>
            <source>状态</source>
            <translation>Status</translation>
        </message>
        <message>
            <source>光斑编号</source>
            <translation>Spot ID</translation>
        </message>
        <message>
            <source>标记失效</source>
            <translation>Mark Invalid</translation>
        </message>
        <message>
            <source>清除所选 ROI</source>
            <translation>Clear Selected ROIs</translation>
        </message>
        <message>
            <source>复位视图</source>
            <translation>Reset View</translation>
        </message>
        <message>
            <source>设置后跳到下一个未设置晶体</source>
            <translation>Auto-advance</translation>
        </message>
        <message>
            <source>未设置</source>
            <translation>Unassigned</translation>
        </message>
        <message>
            <source>已失效</source>
            <translation>Invalid</translation>
        </message>
        <message>
            <source>矩形 ROI</source>
            <translation>Rectangular ROI</translation>
        </message>
        <message>
            <source>掩膜</source>
            <translation>Mask</translation>
        </message>
        <message>
            <source>匹配时请选择一个晶体。</source>
            <translation>Select one crystal to assign a mask.</translation>
        </message>
        <message>
            <source>此处没有光斑掩膜。请点击着色区域。</source>
            <translation>No spot mask here. Click a colored area.</translation>
        </message>
        <message>
            <source>光斑 %1</source>
            <translation>Spot %1</translation>
        </message>
        <message>
            <source>%1 已匹配光斑 %2。</source>
            <translation>Assigned spot %2 to %1.</translation>
        </message>
        <message>
            <source>XRI ROI (*.roi.json *.json)</source>
            <translation>XRI ROI (*.roi.json *.json)</translation>
        </message>
        <message>
            <source>无法读取方案。%1</source>
            <translation>Could not read the scheme. %1</translation>
        </message>
        <message>
            <source>XRI ROI (*.roi.json)</source>
            <translation>XRI ROI (*.roi.json)</translation>
        </message>
        <message>
            <source>ROI 方案的文件名应以 .roi.json 结尾。</source>
            <translation>The shared scheme filename must end in .roi.json.</translation>
        </message>
        <message>
            <source>无法保存方案。%1</source>
            <translation>Could not save the scheme. %1</translation>
        </message>
        <message>
            <source>请选择含 LAMBDA 或 MINIPIX 数据的文件。</source>
            <translation>Select a file with LAMBDA or MINIPIX data.</translation>
        </message>
        <message>
            <source>选择晶体后，点击对应光斑。</source>
            <translation>Select a crystal, then click its spot.</translation>
        </message>
        <message>
            <source>已确认 %v / %m</source>
            <translation>%v / %m confirmed</translation>
        </message>
        <message>
            <source>保存通用 ROI…</source>
            <translation>Save shared ROI…</translation>
        </message>
        <message>
            <source>用于谱学</source>
            <translation>Use in spectroscopy</translation>
        </message>
        <message>
            <source>识别范围</source>
            <translation>Frames</translation>
        </message>
        <message>
            <source>识别当前探测器</source>
            <translation>Detect current</translation>
        </message>
        <message>
            <source>识别两台探测器</source>
            <translation>Detect both</translation>
        </message>
        <message>
            <source>载入光斑结果…</source>
            <translation>Load detections…</translation>
        </message>
        <message>
            <source>可同时选择同一扫描的两份旧识别结果。</source>
            <translation>Select one or both detector reports from the same scan.</translation>
        </message>
        <message>
            <source>合并已有 ROI…</source>
            <translation>Merge ROI files…</translation>
        </message>
        <message>
            <source>可选择一份或多份兼容的 ROI 方案，补齐未设置的晶体。</source>
            <translation>Select compatible ROI files to fill unassigned crystals.</translation>
        </message>
        <message>
            <source>请先保存当前通用 ROI。</source>
            <translation>Save the current shared ROI first.</translation>
        </message>
        <message>
            <source>%1 · 识别光斑 · 图块 %2</source>
            <translation>%1 · Detecting spots · Tile %2</translation>
        </message>
        <message>
            <source>LAMBDA %1/60   ·   MINIPIX %2/15</source>
            <translation>LAMBDA %1/60   ·   MINIPIX %2/15</translation>
        </message>
        <message>
            <source>有效 %1 · 失效 %2</source>
            <translation>Valid %1 · Invalid %2</translation>
        </message>
        <message>
            <source>可以保存一份通用 ROI，供谱学、成像和 IXS 使用。</source>
            <translation>Ready to save one ROI file for spectroscopy, imaging and IXS.</translation>
        </message>
        <message>
            <source>%1 · 正在生成掩膜…</source>
            <translation>%1 · Generating masks…</translation>
        </message>
        <message>
            <source>%1 · 正在启动识别…</source>
            <translation>%1 · Starting detection…</translation>
        </message>
        <message>
            <source>%1 识别失败。%2</source>
            <translation>Detection failed on %1. %2</translation>
        </message>
        <message>
            <source>   ·   %1 已识别 %2 个</source>
            <translation>   ·   %1 detected %2 spots</translation>
        </message>
        <message>
            <source>每台探测器请选择一份光斑结果。</source>
            <translation>Select one detection report per detector.</translation>
        </message>
        <message>
            <source>合并已有 ROI 方案</source>
            <translation>Merge existing ROI files</translation>
        </message>
        <message>
            <source>已合并 %1 份 ROI 方案。</source>
            <translation>Merged %1 ROI files.</translation>
        </message>
        <message>
            <source>保存通用 ROI</source>
            <translation>Save shared ROI</translation>
        </message>
        <message>
            <source>扫描的探测器尺寸已改变，请重新核对。</source>
            <translation>Detector dimensions have changed. Check the scan again.</translation>
        </message>
        <message>
            <source>已保存通用 ROI · %1</source>
            <translation>Saved shared ROI · %1</translation>
        </message>
        <message>
            <source>选中未设置</source>
            <translation>Select pending</translation>
        </message>
        <message>
            <source>只选中当前探测器尚未确认的晶体，不改变其状态。</source>
            <translation>Select unconfirmed crystals on this detector without changing their status.</translation>
        </message>
        <message>
            <source>切换到 %1</source>
            <translation>Switch to %1</translation>
        </message>
        <message>
            <source>尚未识别该探测器，可直接识别或载入已有记录。</source>
            <translation>No detection for this detector. Run detection or load existing data.</translation>
        </message>
        <message>
            <source>选中一个晶体，再点击光斑或编号。绿色为已匹配，黄色为保留的原 ROI。</source>
            <translation>Select a crystal, then click a spot or number. Green shows matches and yellow shows retained ROIs.</translation>
        </message>
        <message>
            <source>保留掩膜</source>
            <translation>Retained mask</translation>
        </message>
        <message>
            <source>已标记 %1 个晶体失效。</source>
            <translation>Crystals marked invalid · %1</translation>
        </message>
        <message>
            <source>已清除 %1 个晶体的设置。</source>
            <translation>Crystals cleared · %1</translation>
        </message>
        <message>
            <source>补画矩形</source>
            <translation>Draw ROI</translation>
        </message>
        <message>
            <source>先选一个晶体，再拖动框选漏检的光斑。</source>
            <translation>Select a crystal, then drag a rectangle around the missing spot.</translation>
        </message>
        <message>
            <source>请先识别当前探测器，获取底图后再补框。</source>
            <translation>Run detection on this detector to display the scan before drawing.</translation>
        </message>
        <message>
            <source>未检测到光斑。请补画矩形、合并已有 ROI 或核对后标记失效。</source>
            <translation>No spots found. Draw missing ROIs, merge saved ROIs or review and mark invalid crystals.</translation>
        </message>
        <message>
            <source>在探测器图上拖动框选。松开后自动返回光斑匹配。</source>
            <translation>Drag to draw on the detector. Release to return to spot matching.</translation>
        </message>
        <message>
            <source>%1 已补画矩形 ROI · %2 × %3 px</source>
            <translation>%1 · Added rectangular ROI · %2 × %3 px</translation>
        </message>
        <message>
            <source>像素数</source>
            <translation>Pixels</translation>
        </message>
        <message>
            <source>参考粗配对…</source>
            <translation>Match by Reference…</translation>
        </message>
        <message>
            <source>按参考位置给未设置晶体推荐识别掩膜。先预览，再应用。</source>
            <translation>Preview detected masks near reference positions for unassigned crystals.</translation>
        </message>
        <message>
            <source>匹配状态已改变，请重新预览。</source>
            <translation>Assignments have changed. Open the preview again.</translation>
        </message>
        <message>
            <source>已按参考位置配对 %1 个光斑，请核对晶体编号。</source>
            <translation>Matched %1 spots by position. Check the crystal labels.</translation>
        </message>
    </context>
    <context>
        <name>RoiDialog</name>
        <message>
            <source>有效</source>
            <translation>Valid</translation>
        </message>
        <message>
            <source>失效</source>
            <translation>Invalid</translation>
        </message>
        <message>
            <source>未设置</source>
            <translation>Unassigned</translation>
        </message>
        <message>
            <source> · 第一步：75 个分析晶体 ROI</source>
            <translation> · Step 1: ROIs for 75 Analyzer Crystals</translation>
        </message>
        <message>
            <source>全部帧叠加（原始计数）</source>
            <translation>Sum (raw counts)</translation>
        </message>
        <message>
            <source>单帧（原始计数）</source>
            <translation>Frame (raw counts)</translation>
        </message>
        <message>
            <source>帧</source>
            <translation>Frame</translation>
        </message>
        <message>
            <source>复位视图</source>
            <translation>Reset View</translation>
        </message>
        <message>
            <source>设置后跳到下一个未设置晶体</source>
            <translation>Auto-advance</translation>
        </message>
        <message>
            <source>显示 X/Y 剖面图</source>
            <translation>Show X/Y Profiles</translation>
        </message>
        <message>
            <source>LAMBDA · VB / HL / VU / HB · 60 个晶体</source>
            <translation>LAMBDA · VB / HL / VU / HB · 60 crystals</translation>
        </message>
        <message>
            <source>MINIPIX · VD · 15 个晶体</source>
            <translation>MINIPIX · VD · 15 crystals</translation>
        </message>
        <message>
            <source>探测器</source>
            <translation>Detector</translation>
        </message>
        <message>
            <source>X（列）</source>
            <translation>X (column)</translation>
        </message>
        <message>
            <source>Y（行）</source>
            <translation>Y (row)</translation>
        </message>
        <message>
            <source>定位到当前 ROI 中心</source>
            <translation>Go to Current ROI Center</translation>
        </message>
        <message>
            <source>剖面对数显示</source>
            <translation>Log scale for profiles</translation>
        </message>
        <message>
            <source>晶体</source>
            <translation>Crystal</translation>
        </message>
        <message>
            <source>状态</source>
            <translation>Status</translation>
        </message>
        <message>
            <source>ROI [x1,x2) × [y1,y2)</source>
            <translation>ROI [x1,x2) × [y1,y2)</translation>
        </message>
        <message>
            <source>应用坐标 / 设为有效</source>
            <translation>Apply Coordinates / Mark Valid</translation>
        </message>
        <message>
            <source>下一个未设置晶体</source>
            <translation>Next Unassigned Crystal</translation>
        </message>
        <message>
            <source>标记失效</source>
            <translation>Mark Invalid</translation>
        </message>
        <message>
            <source>清除重选</source>
            <translation>Clear for Reselection</translation>
        </message>
        <message>
            <source>加载 ROI 方案…</source>
            <translation>Load ROI Scheme…</translation>
        </message>
        <message>
            <source>保存 ROI 方案…</source>
            <translation>Save ROI Scheme…</translation>
        </message>
        <message>
            <source>完成 ROI 选取</source>
            <translation>Finish ROI Selection</translation>
        </message>
        <message>
            <source>返回（保留草稿）</source>
            <translation>Back (Keep Draft)</translation>
        </message>
        <message>
            <source>保存 ROI 方案</source>
            <translation>Save ROI Scheme</translation>
        </message>
        <message>
            <source>加载 ROI 方案</source>
            <translation>Load ROI Scheme</translation>
        </message>
        <message>
            <source>采样预览不能用于精确 ROI，请使用全部帧叠加模式。</source>
            <translation>Sampled previews are unsuitable for precise ROI selection. Use the sum of all frames.</translation>
        </message>
        <message>
            <source>共 75 个 · 有效 %1 · 失效 %2 · 未设置 %3</source>
            <translation>75 total · %1 valid · %2 invalid · %3 unassigned</translation>
        </message>
        <message>
            <source>批量标记失效（%1）</source>
            <translation>Mark %1 Invalid</translation>
        </message>
        <message>
            <source>请选择晶体</source>
            <translation>Select a crystal</translation>
        </message>
        <message>
            <source>当前：%1 · %2</source>
            <translation>Current: %1 · %2</translation>
        </message>
        <message>
            <source>框选 ROI 时请只选择一个晶体。</source>
            <translation>Select one crystal before drawing an ROI.</translation>
        </message>
        <message>
            <source>当前晶体属于另一台探测器，请在对应图像上框选。</source>
            <translation>The selected crystal belongs to another detector. Draw the ROI on that detector's image.</translation>
        </message>
        <message>
            <source>ROI 必须位于探测器内，且 x2 &gt; x1、y2 &gt; y1。</source>
            <translation>The ROI must be within the detector with x2 &gt; x1 and y2 &gt; y1.</translation>
        </message>
        <message>
            <source>75 个晶体均已处理，可完成选取。</source>
            <translation>All 75 crystals have been set. You can finish ROI selection.</translation>
        </message>
        <message>
            <source>ROI 方案已保存：</source>
            <translation>ROI scheme saved: </translation>
        </message>
        <message>
            <source>ROI 方案过大。</source>
            <translation>The ROI scheme is too large.</translation>
        </message>
        <message>
            <source>X / Y 像素剖面</source>
            <translation>X / Y pixel profiles</translation>
        </message>
        <message>
            <source>已选 %1 个晶体</source>
            <translation>%1 crystals selected</translation>
        </message>
        <message>
            <source>拖动框选 ROI。</source>
            <translation>Drag to select an ROI.</translation>
        </message>
        <message>
            <source>正在读取 %1：%2%</source>
            <translation>Reading %1: %2%</translation>
        </message>
        <message>
            <source>正在读取探测器图像…</source>
            <translation>Reading detector images…</translation>
        </message>
        <message>
            <source>仅当前探测器</source>
            <translation>Active detector only</translation>
        </message>
        <message>
            <source>随晶体表切换探测器，放大显示当前一幅图。</source>
            <translation>Show the selected crystal's detector at full width.</translation>
        </message>
        <message>
            <source>单击已有框定位晶体，拖动绘制 ROI，滚轮缩放。</source>
            <translation>Click a box to locate its crystal. Drag to draw an ROI. Scroll to zoom.</translation>
        </message>
        <message>
            <source>ROI 中心</source>
            <translation>ROI center</translation>
        </message>
        <message>
            <source>对数</source>
            <translation>Log</translation>
        </message>
        <message>
            <source>单击框选择晶体，Ctrl+单击多选，Shift+单击移动到光斑中心。拖动绘制，滚轮缩放。</source>
            <translation>Click a box to select a crystal. Ctrl-click to toggle, Shift-click to place its centre. Drag to draw and scroll to zoom.</translation>
        </message>
        <message>
            <source>采用所选参考</source>
            <translation>Apply Reference</translation>
        </message>
        <message>
            <source>只把所选未设置晶体的参考位置复制到草稿，保留有效和失效的晶体。</source>
            <translation>Copy reference positions for selected unassigned crystals. Keep valid and excluded crystals unchanged.</translation>
        </message>
        <message>
            <source>寻找临近光斑…</source>
            <translation>Find Nearby Spots…</translation>
        </message>
        <message>
            <source>默认搜索全部晶体，也可在预览中切换到「仅所选晶体」。确认后才应用勾选的结果。</source>
            <translation>Search all crystals by default. Switch to Selected crystals only in the preview if needed. Confirm to apply the checked results.</translation>
        </message>
        <message>
            <source>Shift+单击放置中心 · Ctrl / Shift 多选表格行</source>
            <translation>Shift-click to centre</translation>
        </message>
        <message>
            <source>撤销</source>
            <translation>Undo</translation>
        </message>
        <message>
            <source>撤销上一次 ROI 编辑（Ctrl+Z）</source>
            <translation>Undo the last ROI edit (Ctrl+Z)</translation>
        </message>
        <message>
            <source>已关闭参考位置。</source>
            <translation>Reference positions hidden.</translation>
        </message>
        <message>
            <source>虚线为参考位置，可采用所选参考或直接寻斑。</source>
            <translation>Dashed guides show references. Apply them or find nearby spots.</translation>
        </message>
        <message>
            <source>已标记 %1 个晶体失效。</source>
            <translation>Marked %1 crystals invalid.</translation>
        </message>
        <message>
            <source>已清除 %1 个晶体的设置。</source>
            <translation>Cleared %1 crystals.</translation>
        </message>
        <message>
            <source>所选晶体均未设置。</source>
            <translation>The selected crystals are already unassigned.</translation>
        </message>
        <message>
            <source>%1 整组平移 · ΔX %2 px · ΔY %3 px</source>
            <translation>Moved %1 · ΔX %2 px · ΔY %3 px</translation>
        </message>
        <message>
            <source> · %1 个 ROI 已裁边</source>
            <translation> · %1 ROIs clipped</translation>
        </message>
        <message>
            <source>已采用 %1 个参考位置。</source>
            <translation>Applied %1 reference positions.</translation>
        </message>
        <message>
            <source>已应用 %1 个寻斑结果。</source>
            <translation>Applied %1 spot positions.</translation>
        </message>
        <message>
            <source>已撤销上一次 ROI 编辑。</source>
            <translation>Last ROI edit undone.</translation>
        </message>
        <message>
            <source>Ctrl 多选，Shift 连选，Ctrl+A 全选，Delete 清除所选。</source>
            <translation>Ctrl-click to toggle, Shift-click for a range, Ctrl+A for all, Delete to clear.</translation>
        </message>
        <message>
            <source>模组</source>
            <translation>Module</translation>
        </message>
        <message>
            <source>选中本组</source>
            <translation>Select Module</translation>
        </message>
        <message>
            <source>允许裁边</source>
            <translation>Clip at edges</translation>
        </message>
        <message>
            <source>平移或寻斑越界时，舍弃探测器外的像素。完全越界仍拒绝移动。</source>
            <translation>Clip pixels outside the detector when shifting or locating a spot. Fully off-detector moves are rejected.</translation>
        </message>
        <message>
            <source>整组平移</source>
            <translation>Shift module</translation>
        </message>
        <message>
            <source>整组左移</source>
            <translation>Move module left</translation>
        </message>
        <message>
            <source>整组上移</source>
            <translation>Move module up</translation>
        </message>
        <message>
            <source>整组下移</source>
            <translation>Move module down</translation>
        </message>
        <message>
            <source>整组右移</source>
            <translation>Move module right</translation>
        </message>
        <message>
            <source>清除所选晶体的坐标和掩膜，恢复为未设置。支持 Ctrl / Shift 多选。</source>
            <translation>Clear coordinates and masks for the selected crystals. Use Ctrl or Shift to select multiple rows.</translation>
        </message>
        <message>
            <source>XRI ROI (*.roi.json *.json)</source>
            <translation>XRI ROI (*.roi.json *.json)</translation>
        </message>
        <message>
            <source>清除所选（%1）</source>
            <translation>Clear Selected (%1)</translation>
        </message>
        <message>
            <source>参考坐标（未采用）</source>
            <translation>Reference only</translation>
        </message>
        <message>
            <source>请先选中当前探测器上有 ROI 或参考位置的一个晶体。</source>
            <translation>Select one crystal with an ROI or reference on this detector first.</translation>
        </message>
        <message>
            <source>放置后 ROI 将越界，请调整中心或允许裁边。</source>
            <translation>The ROI would cross the edge. Adjust the centre or enable clipping.</translation>
        </message>
    </context>
    <context>
        <name>ScientificPlot</name>
        <message><source>左键框选放大</source><translation>Drag to Zoom</translation></message>
        <message><source>复位</source><translation>Reset</translation></message>
        <message><source>网格</source><translation>Grid</translation></message>
        <message>
            <source>滚轮缩放 · 双击复位</source>
            <translation>Scroll to zoom · Double-click to reset</translation>
        </message>
        <message>
            <source>拖动框选当前晶体 · 滚轮缩放 · 双击复位 · Esc 取消框选</source>
            <translation>Drag a box for the selected crystal · Scroll to zoom · Double-click to reset · Esc to cancel</translation>
        </message>
        <message>
            <source>复位坐标范围</source>
            <translation>Reset Axis Limits</translation>
        </message>
        <message>
            <source>主刻度网格</source>
            <translation>Major Grid Lines</translation>
        </message>
        <message>
            <source>次刻度</source>
            <translation>Minor Ticks</translation>
        </message>
        <message>
            <source>拖动框选放大 · Shift 拖动平移 · 双击复位 · Esc 取消</source>
            <translation>Drag to zoom · Shift-drag to pan · Double-click to reset · Esc to cancel</translation>
        </message>
    </context>
    <context>
        <name>Spectroscopy</name>
        <message><source>剔除首帧后不足两个不同能量点</source><translation>Fewer than two distinct energies remain after skipping the first frame</translation></message>
        <message><source>不能重复叠加同一扫描文件。</source><translation>The same scan file cannot be combined twice.</translation></message>
        <message><source>扫描的探测器尺寸与弹性标定不一致。</source><translation>Detector dimensions in the scan differ from the elastic calibration.</translation></message>
        <message><source>请先提取扫描谱。</source><translation>Extract the scan spectra first.</translation></message>
        <message><source>请至少勾选一个扫描。</source><translation>Check at least one scan.</translation></message>
        <message><source>I0 跌幅阈值须介于 0% 与 100% 之间。</source><translation>The I0 drop threshold must be between 0% and 100%.</translation></message>
        <message>
            <source>参考扫描与 ROI 探测器尺寸不一致。</source>
            <translation>Reference detector dimensions differ from those of the ROI.</translation>
        </message>
        <message>
            <source>像素谱矩阵过大，请缩小初始 ROI。</source>
            <translation>The pixel spectra matrix is too large. Select a smaller initial ROI.</translation>
        </message>
        <message>
            <source>ROI 超出参考扫描范围。</source>
            <translation>ROI exceeds the reference detector bounds.</translation>
        </message>
        <message>
            <source>请选择有效的晶体 ROI。</source>
            <translation>Select a valid crystal ROI.</translation>
        </message>
        <message>
            <source>谱分辨掩膜与初始 ROI 不匹配。</source>
            <translation>Spectral mask does not match the initial ROI.</translation>
        </message>
        <message>
            <source>已取消谱学计算。</source>
            <translation>Spectroscopy calculation canceled.</translation>
        </message>
        <message>
            <source>向量读取失败或长度不匹配：%1
%2</source>
            <translation>Could not read the vector, or its length does not match: %1
%2</translation>
        </message>
        <message>
            <source>找不到实测能量轴，请指定能量数据集。</source>
            <translation>No measured energy axis found. Specify an energy dataset.</translation>
        </message>
        <message>
            <source>掩膜或拟合参数无效。</source>
            <translation>Invalid mask or fitting settings.</translation>
        </message>
        <message>
            <source>grid_scan 属于成像数据，不能作为一维谱学扫描：%1</source>
            <translation>grid_scan is imaging data and cannot be used as a one-dimensional spectroscopy scan: %1</translation>
        </message>
        <message>
            <source>能量扫描至少需要两个点。</source>
            <translation>An energy scan needs at least two points.</translation>
        </message>
        <message>
            <source>能量轴包含非有限值或非正能量。</source>
            <translation>The energy axis contains nonfinite or nonpositive values.</translation>
        </message>
        <message>
            <source>I0 存在零值或非有限值且无法修复，请检查扫描或关闭归一化。</source>
            <translation>I0 contains zero or nonfinite values that could not be repaired. Check the scan or disable normalization.</translation>
        </message>
        <message>
            <source>探测器帧数与能量轴不一致：%1</source>
            <translation>The detector frame count does not match the energy axis: %1</translation>
        </message>
        <message>
            <source>XRS 探测器尺寸与弹性标定不一致。</source>
            <translation>The XRS detector dimensions do not match the elastic calibration.</translation>
        </message>
        <message>
            <source>探测器包含非有限计数。</source>
            <translation>The detector data contain nonfinite counts.</translation>
        </message>
        <message>
            <source>ROI 内出现非有限计数。</source>
            <translation>An ROI contains nonfinite counts.</translation>
        </message>
        <message>
            <source>拟合至少需要 8 个有效能量点。</source>
            <translation>The fit requires at least eight valid energy points.</translation>
        </message>
        <message>
            <source>拟合数据含非有限值。</source>
            <translation>The fit data contain nonfinite values.</translation>
        </message>
        <message>
            <source>谱线为空、全零或无峰形变化。</source>
            <translation>The spectrum is empty, all zero, or lacks peak structure.</translation>
        </message>
        <message>
            <source>能量范围为零。</source>
            <translation>The energy range is zero.</translation>
        </message>
        <message>
            <source>拟合未收敛。</source>
            <translation>The fit did not converge.</translation>
        </message>
        <message>
            <source>拟合峰高非正。</source>
            <translation>The fitted peak height is not positive.</translation>
        </message>
        <message>
            <source>弹性峰中心超出允许范围。</source>
            <translation>The elastic peak center is outside the allowed range.</translation>
        </message>
        <message>
            <source>FWHM 超过阈值。</source>
            <translation>FWHM exceeds the threshold.</translation>
        </message>
        <message>
            <source>R² 低于阈值。</source>
            <translation>R² is below the threshold.</translation>
        </message>
        <message>
            <source>请先完成 ROI：未设置的晶体应框选或标记失效。</source>
            <translation>Finish ROI selection by drawing or marking invalid each unassigned crystal.</translation>
        </message>
        <message>
            <source>没有有效晶体 ROI。</source>
            <translation>No valid crystal ROIs.</translation>
        </message>
        <message>
            <source>人工标记失效。</source>
            <translation>Marked invalid manually.</translation>
        </message>
        <message>
            <source>ROI 超出当前探测器：%1</source>
            <translation>ROI outside the current detector: %1</translation>
        </message>
        <message>
            <source>自动调整后 ROI 为空：%1</source>
            <translation>ROI is empty after automatic adjustment: %1</translation>
        </message>
        <message>
            <source>筛选或剔除重叠后无有效像素。</source>
            <translation>No valid pixels remain after filtering or overlap removal.</translation>
        </message>
        <message>
            <source>请至少勾选一个 XRS 扫描。</source>
            <translation>Select at least one XRS scan.</translation>
        </message>
        <message>
            <source>不能重复叠加同一 XRS 文件。</source>
            <translation>The same XRS file cannot be combined twice.</translation>
        </message>
        <message>
            <source>请先提取 XRS 谱。</source>
            <translation>Extract XRS spectra first.</translation>
        </message>
        <message>
            <source>能量步长或 Q 范围无效。</source>
            <translation>Invalid energy step or Q range.</translation>
        </message>
        <message>
            <source>人工失效</source>
            <translation>Manually marked invalid</translation>
        </message>
        <message>
            <source>缺少模组角度 %1，请指定角度来源或手动填写。</source>
            <translation>Module angle %1 is missing. Choose an angle source or enter it manually.</translation>
        </message>
        <message>
            <source>Q/dQ 计算失败：%1，检查角度和几何参数。</source>
            <translation>Q/dQ calculation failed for %1. Check angles and geometry settings.</translation>
        </message>
        <message>
            <source>手动排除</source>
            <translation>Manually excluded</translation>
        </message>
        <message>
            <source>未选模组</source>
            <translation>Module not selected</translation>
        </message>
        <message>
            <source>Q 超出范围</source>
            <translation>Q out of range</translation>
        </message>
        <message>
            <source>没有通过 ROI、拟合质量、模组和 Q 筛选的晶体。</source>
            <translation>No crystal passed ROI, fit quality, module, and Q screening.</translation>
        </message>
        <message>
            <source>所选谱没有共同能量转移范围。</source>
            <translation>The selected spectra have no common energy-transfer range.</translation>
        </message>
        <message>
            <source>插值点超过 200000，请增大步长。</source>
            <translation>More than 200,000 interpolation points. Increase the step size.</translation>
        </message>
        <message>
            <source>共同范围内不足两个插值点。</source>
            <translation>Fewer than two interpolation points in the common range.</translation>
        </message>
        <message>
            <source>没有可保存的叠加结果。</source>
            <translation>There is no combined result to save.</translation>
        </message>
        <message>
            <source>输出目录已存在，请选择新名称，避免覆盖。</source>
            <translation>The output directory exists. Choose a new name to avoid overwriting it.</translation>
        </message>
        <message>
            <source>不能创建输出目录。</source>
            <translation>Could not create the output directory.</translation>
        </message>
        <message>
            <source>写入失败：%1</source>
            <translation>Write failed: %1</translation>
        </message>
        <message>
            <source>不能完成输出目录重命名。</source>
            <translation>Could not rename the output directory.</translation>
        </message>
        <message>
            <source>
未完成输出目录：</source>
            <translation>
Incomplete output directory: </translation>
        </message>
    </context>
    <context>
        <name>SpectroscopyDialog</name>
        <message><source>剔除首帧</source><translation>Skip first frame</translation></message>
        <message><source>弹性峰拟合前，逐个晶体判断是否剔除首帧。</source><translation>Check each crystal separately before deciding whether to skip the first frame in the elastic fit.</translation></message>
        <message><source>每次扫描逐个晶体判断是否剔除首帧。第 4、5 步共用此设置。</source><translation>Check each crystal in each scan to decide whether to skip the first frame. Steps 4 and 5 share this setting.</translation></message>
        <message><source> · 已剔除首帧</source><translation> · First frame skipped</translation></message>
        <message><source>已存弹性标定未剔除首帧。重新拟合后生效。</source><translation>The saved calibration kept the first frame. Refit to apply this setting.</translation></message>
        <message><source>旧结果未剔除首帧。请重新计算 Q 并叠加。</source><translation>The saved sum kept the first frame. Recalculate Q and sum to apply this setting.</translation></message>
        <message><source>叠加时已剔除 %1 个首帧数据点</source><translation>First-frame points excluded from the sum: %1</translation></message>
        <message><source>修复 I0 孤立低点</source><translation>Repair I0 dips</translation></message>
        <message><source>样品</source><translation>Sample</translation></message>
        <message>
            <source>先选择样品，再点「添加测量」选择类型和吸收边。</source>
            <translation>Choose a sample, then use Add measurement to select the type and edge.</translation>
        </message>
        <message>
            <source>在右侧确认修改，或按 Ctrl+W 取消。</source>
            <translation>Confirm on the right or press Ctrl+W to cancel.</translation>
        </message>
        <message>
            <source>切换或添加项目中的样品</source>
            <translation>Switch or add a sample in this project</translation>
        </message>
        <message>
            <source>XRI 项目与配置 (*.xri *.json)</source>
            <translation>XRI projects and configurations (*.xri *.json)</translation>
        </message>
        <message>
            <source>谱学结果快照无效。</source>
            <translation>Invalid saved spectroscopy results.</translation>
        </message>
        <message>
            <source>已恢复「%1」的谱线及分析进度。</source>
            <translation>Restored spectra and analysis progress for %1.</translation>
        </message>
        <message>
            <source>保存项目</source>
            <translation>Save project</translation>
        </message>
        <message>
            <source>保存整个项目，包括所有样品、吸收边、原始谱与处理结果。</source>
            <translation>Save the entire project, including all samples, absorption edges, original spectra and processed results.</translation>
        </message>
        <message>
            <source>当前测量</source>
            <translation>Measurement</translation>
        </message>
        <message>
            <source>选择测量</source>
            <translation>Select a measurement</translation>
        </message>
        <message>
            <source>样品与测量</source>
            <translation>Sample and measurements</translation>
        </message>
        <message>
            <source>切换或新建样品</source>
            <translation>Switch or create a sample</translation>
        </message>
        <message>
            <source>测量</source>
            <translation>Measurement</translation>
        </message>
        <message>
            <source>添加测量…</source>
            <translation>Add measurement…</translation>
        </message>
        <message>
            <source>删除测量…</source>
            <translation>Delete measurement…</translation>
        </message>
        <message>
            <source>重命名测量</source>
            <translation>Rename measurement</translation>
        </message>
        <message>
            <source>测量名称</source>
            <translation>Measurement name</translation>
        </message>
        <message>
            <source>请使用非空且未重复的测量名称。</source>
            <translation>Enter a unique, nonempty measurement name.</translation>
        </message>
        <message>
            <source>删除测量</source>
            <translation>Delete measurement</translation>
        </message>
        <message>
            <source>删除样品中的测量「%1」及其扫描配置？扫描和已保存的结果文件会保留。</source>
            <translation>Remove measurement “%1” and its scan settings from the sample? Scan files and saved results will be kept.</translation>
        </message>
        <message>
            <source>当前测量的扣除壳层</source>
            <translation>Shells to subtract for this measurement</translation>
        </message>
        <message>
            <source>保存当前总谱，在数据比较中确认要导入的列。</source>
            <translation>Save the total spectrum and confirm its columns in Data Comparison.</translation>
        </message>
        <message>
            <source>请等待谱学处理完成。</source>
            <translation>Wait for spectroscopy processing to finish.</translation>
        </message>
        <message>
            <source>样品中的谱学设置无效。</source>
            <translation>Invalid spectroscopy settings in the sample.</translation>
        </message>
        <message>
            <source>已载入 %1 项测量：%2。</source>
            <translation>Loaded %1 measurements from %2.</translation>
        </message>
        <message>
            <source>谱学方案中的测量无效。</source>
            <translation>Invalid measurements in the spectroscopy configuration.</translation>
        </message>
        <message>
            <source>添加测量</source>
            <translation>Add measurement</translation>
        </message>
        <message>
            <source>已添加测量「%1」，请为它添加扫描。</source>
            <translation>Added “%1”. Add scans for this measurement.</translation>
        </message>
        <message>
            <source>当前测量「%1」。点击下一步按该测量的方案计算。</source>
            <translation>Current measurement “%1”. Click Next to run with its settings.</translation>
        </message>
        <message>
            <source>请先添加扫描或选择测量。</source>
            <translation>Add a scan or select a measurement first.</translation>
        </message>
        <message>
            <source>记录上次处理状态。切换测量或重新载入方案后，可按该测量的配置重新计算。</source>
            <translation>Shows the previous processing status. After switching measurements or reloading the file, you can rerun using the stored settings.</translation>
        </message>
        <message>
            <source>切换测量将返回第 1 步，保留各项测量的设置。</source>
            <translation>Switching returns to step 1 and keeps the settings of each measurement.</translation>
        </message>
        <message>
            <source>正在处理当前测量…</source>
            <translation>Processing the current measurement…</translation>
        </message>
        <message>
            <source>直接添加扫描，也可以指定吸收边和测量类型。</source>
            <translation>Add scans directly or specify the absorption edge and measurement type.</translation>
        </message>
        <message>
            <source>已在当前测量</source>
            <translation>Already in this measurement</translation>
        </message>
        <message>
            <source>导入扫描后可在此选择。网格扫描用于成像，不列在这里。</source>
            <translation>Choose imported scans here. Grid scans are available in Imaging.</translation>
        </message>
        <message>
            <source>选中 %1 个，已在当前测量 %2 个，可添加 %3 个。</source>
            <translation>%1 selected, %2 already included, %3 available to add.</translation>
        </message>
        <message>
            <source>单选可设为弹性参考。按 Ctrl 或 Shift 多选后添加。</source>
            <translation>Select one elastic reference, or use Ctrl or Shift to select multiple scans.</translation>
        </message>
        <message>
            <source>测量 %1</source>
            <translation>Measurement %1</translation>
        </message>
        <message>
            <source>请为当前测量添加并勾选扫描。</source>
            <translation>Add and check scans for the current measurement.</translation>
        </message>
        <message>
            <source>用主程序的保存位置记录当前样品的所有测量与处理设置。</source>
            <translation>Save all measurements and settings of this sample at the location managed by XRI.</translation>
        </message>
        <message>
            <source>保存样品</source>
            <translation>Save sample</translation>
        </message>
        <message>
            <source>保存并比较</source>
            <translation>Save and compare</translation>
        </message>
        <message>
            <source>空气本底已扣 %1 / %2</source>
            <translation>Air subtracted for %1 / %2</translation>
        </message>
        <message>
            <source> 等 %1 个</source>
            <translation> (%1 total)</translation>
        </message>
        <message>
            <source>保留原谱 %1</source>
            <translation>Uncorrected %1</translation>
        </message>
        <message>
            <source>均值为负 %1</source>
            <translation>Negative mean %1</translation>
        </message>
        <message>
            <source> 空气本底已扣 %1 个，保留原谱 %2 个。</source>
            <translation> Air subtracted for %1 crystals. Original retained for %2.</translation>
        </message>
        <message>
            <source> %1 个晶体扣后均值为负，请检查纳入表。</source>
            <translation> %1 crystals have negative means. Check the inclusion table.</translation>
        </message>
        <message>
            <source>选择独立空气空白扫描</source>
            <translation>Select a separate air blank scan</translation>
        </message>
        <message>
            <source>扫描文件 (*.nxs *.h5 *.hdf5);;所有文件 (*)</source>
            <translation>Scan files (*.nxs *.h5 *.hdf5);;All files (*)</translation>
        </message>
        <message>
            <source>扣前</source>
            <translation>Before</translation>
        </message>
        <message>
            <source>保留原谱</source>
            <translation>Original retained</translation>
        </message>
        <message>
            <source>空气本底</source>
            <translation>Air background</translation>
        </message>
        <message>
            <source>扣后</source>
            <translation>After</translation>
        </message>
        <message>
            <source>空气扣除对比（总谱）</source>
            <translation>Air subtraction (total)</translation>
        </message>
        <message><source>取消</source><translation>Cancel</translation></message>
        <message><source>4 IXS 与 I0</source><translation>4 IXS and I0</translation></message>
        <message><source>IXS 扫描</source><translation>IXS Scans</translation></message>
        <message><source>从首个扫描读取</source><translation>Read from first scan</translation></message>
        <message><source>其他 IXS</source><translation>Other IXS</translation></message>
        <message><source>分组</source><translation>Group</translation></message>
        <message><source>删除扫描分组</source><translation>Delete Scan Group</translation></message>
        <message><source>声子</source><translation>Phonon</translation></message>
        <message><source>已新建分组「%1」，请添加该组的扫描。</source><translation>Group “%1” created. Add scans to the group.</translation></message>
        <message><source>已载入 %1 个扫描分组：%2。</source><translation>Loaded %1 scan groups from %2.</translation></message>
        <message><source>当前扫描叠加图</source><translation>Current scan projection</translation></message>
        <message><source>扫描 I0</source><translation>Scan I0</translation></message>
        <message><source>扫描或归一化参数已变更，请重新提取。</source><translation>Scans or normalization settings have changed. Extract the spectra again.</translation></message>
        <message><source>扫描类型</source><translation>Scan Type</translation></message>
        <message><source>扫描能量 / keV</source><translation>Scan Energy / keV</translation></message>
        <message><source>扫描谱除以 |I0|</source><translation>Divide scan spectra by |I0|</translation></message>
        <message><source>提取 IXS</source><translation>Extract IXS</translation></message>
        <message><source>新建扫描分组</source><translation>New Scan Group</translation></message>
        <message><source>添加 IXS 扫描</source><translation>Add IXS Scans</translation></message>
        <message><source>等离激元</source><translation>Plasmon</translation></message>
        <message><source>请为当前分组添加并勾选扫描。</source><translation>Add and check scans for the current group.</translation></message>
        <message><source>请先选择扫描分组。</source><translation>Select a scan group first.</translation></message>
        <message><source>谱学方案中的扫描类型无效。</source><translation>The spectroscopy configuration contains an invalid scan type.</translation></message>
        <message><source>重命名分组</source><translation>Rename Group</translation></message>
        <message><source>参数已修改。请先点击「%1」，计算成功后再进入下一步。</source><translation>Settings changed. Click “%1” and finish the calculation before continuing.</translation></message>
        <message><source>Compton 设置已修改。请先使用 Full Scan 或完成 Compton 峰拼接。</source><translation>Compton settings changed. Use Full Scan or finish splicing the Compton peak before continuing.</translation></message>
        <message><source>背景设置已修改。请先执行「批量扣除」或「使用原谱」。</source><translation>Background settings changed. Run “Batch subtraction” or “Use original spectra” before continuing.</translation></message>
        <message>
            <source>测量 Compton</source>
            <translation>Compton measured</translation>
        </message>
        <message>
            <source>无法从内置表读取元素列表。</source>
            <translation>Could not read the element list from the built-in table.</translation>
        </message>
        <message>
            <source>选择元素</source>
            <translation>Select an element</translation>
        </message>
        <message>
            <source>选择目标壳层</source>
            <translation>Select the target shell</translation>
        </message>
        <message>
            <source>元素</source>
            <translation>Element</translation>
        </message>
        <message>
            <source>目标壳层</source>
            <translation>Target Shell</translation>
        </message>
        <message>
            <source>分组名称</source>
            <translation>Group Name</translation>
        </message>
        <message>
            <source>新建分组</source>
            <translation>Create Group</translation>
        </message>
        <message>
            <source>%1（已存在）</source>
            <translation>%1 (already exists)</translation>
        </message>
        <message>
            <source>元素与化学比</source>
            <translation>Elements and Stoichiometric Ratios</translation>
        </message>
        <message>
            <source>例如 Li:1, Ni:0.8, Co:0.1, Mn:0.1, O:2</source>
            <translation>e.g. Li:1, Ni:0.8, Co:0.1, Mn:0.1, O:2</translation>
        </message>
        <message>
            <source>内置默认表 · ComptonProfiles.dat</source>
            <translation>Built-in default · ComptonProfiles.dat</translation>
        </message>
        <message>
            <source>恢复默认</source>
            <translation>Restore Default</translation>
        </message>
        <message>
            <source>HF 壳层表</source>
            <translation>HF Shell Table</translation>
        </message>
        <message>
            <source>选择 DABAX HF 壳层数据</source>
            <translation>Select DABAX HF Shell Data</translation>
        </message>
        <message>
            <source>当前分组的扣除壳层</source>
            <translation>Shells to Subtract for This Group</translation>
        </message>
        <message>
            <source>选壳层…</source>
            <translation>Choose Shells…</translation>
        </message>
        <message>
            <source>例如 O:K 或 C:1</source>
            <translation>e.g. O:K or C:1</translation>
        </message>
        <message>
            <source>选择「%1」要扣除的 HF 壳层</source>
            <translation>Select HF Shells to Subtract for %1</translation>
        </message>
        <message>
            <source>未在当前组分及 HF 表中找到：%1</source>
            <translation>Missing from the current composition or HF table: %1</translation>
        </message>
        <message>
            <source>%1 · 结合能 %2 eV</source>
            <translation>%1 · Binding energy %2 eV</translation>
        </message>
        <message>
            <source>XRS 扫描与元素分组</source>
            <translation>XRS Scans and Edge Groups</translation>
        </message>
        <message>
            <source>留空时使用弹性扫描名</source>
            <translation>Defaults to the elastic scan name</translation>
        </message>
        <message>
            <source>样品名称</source>
            <translation>Sample Name</translation>
        </message>
        <message>
            <source>元素边</source>
            <translation>Element Edge</translation>
        </message>
        <message>
            <source>已勾选 / 总数</source>
            <translation>Checked / Total</translation>
        </message>
        <message>
            <source>状态</source>
            <translation>Status</translation>
        </message>
        <message>
            <source>新建分组…</source>
            <translation>New Group…</translation>
        </message>
        <message>
            <source>重命名…</source>
            <translation>Rename…</translation>
        </message>
        <message>
            <source>删除分组…</source>
            <translation>Delete Group…</translation>
        </message>
        <message>
            <source>新建元素边分组</source>
            <translation>New Element-Edge Group</translation>
        </message>
        <message>
            <source>重命名元素边分组</source>
            <translation>Rename Element-Edge Group</translation>
        </message>
        <message>
            <source>删除元素边分组</source>
            <translation>Delete Element-Edge Group</translation>
        </message>
        <message>
            <source>元素边名称，例如 O_K 或 Ni_L3</source>
            <translation>Edge name, for example O_K or Ni_L3</translation>
        </message>
        <message>
            <source>请使用非空且未重复的分组名称。</source>
            <translation>Enter a non-empty, unique group name.</translation>
        </message>
        <message>
            <source>删除方案中的分组「%1」及其扫描配置？扫描和已保存的结果文件会保留。</source>
            <translation>Remove group %1 and its scan settings from the plan? Scan files and saved results will be kept.</translation>
        </message>
        <message>
            <source>当前分组的扫描</source>
            <translation>Scans in the Current Group</translation>
        </message>
        <message>
            <source>选择一个元素边分组，再勾选参与该组计算的扫描。</source>
            <translation>Select an edge group, then check the scans to process in that group.</translation>
        </message>
        <message>
            <source>谱学方案中的元素分组无效。</source>
            <translation>The edge groups in this spectroscopy plan are invalid.</translation>
        </message>
        <message>
            <source>已载入 %1 个元素分组：%2。</source>
            <translation>Loaded %1 edge groups from %2.</translation>
        </message>
        <message>
            <source>已新建分组「%1」，请添加该组的 XRS 扫描。</source>
            <translation>Created group %1. Add its XRS scans.</translation>
        </message>
        <message>
            <source>当前分组「%1」。点击下一步按该组方案计算。</source>
            <translation>Current group: %1. Click Next to process this group.</translation>
        </message>
        <message>
            <source>请先选择元素边分组。</source>
            <translation>Select an element-edge group first.</translation>
        </message>
        <message>
            <source>请为当前元素边分组添加并勾选 XRS 扫描。</source>
            <translation>Add and check the XRS scans for the current edge group.</translation>
        </message>
        <message>
            <source>未处理</source>
            <translation>Pending</translation>
        </message>
        <message>
            <source>已叠加</source>
            <translation>Raw Spectrum Ready</translation>
        </message>
        <message>
            <source>部分完成</source>
            <translation>Partially Complete</translation>
        </message>
        <message>
            <source>已完成</source>
            <translation>Complete</translation>
        </message>
        <message>
            <source>处理中</source>
            <translation>Processing</translation>
        </message>
        <message>
            <source>记录上次处理状态。切换分组或重新载入方案后，可按该组配置重新计算。</source>
            <translation>Status of the last run. After changing groups or reopening the plan, use the group configuration to recalculate.</translation>
        </message>
        <message><source>收起参数面板</source><translation>Collapse parameters</translation></message>
        <message><source>展开参数面板</source><translation>Expand parameters</translation></message>
        <message><source>计算弹性峰</source><translation>Fit elastic peaks</translation></message>
        <message><source>修复 I0 孤立低点及对应帧</source><translation>Repair isolated I0 dips and frames</translation></message>
        <message><source>最小跌幅</source><translation>Minimum drop</translation></message>
        <message><source>已修复点</source><translation>Repaired points</translation></message>
        <message><source>I0 · 已修复 %1 点 · %2</source><translation>I0 · %1 points repaired · %2</translation></message>
        <message><source>已完成确认，所有晶体均保留原 ROI。</source><translation>Review complete. All crystals retain their original ROIs.</translation></message>
        <message><source>%1 的组分掩膜无效。</source><translation>Invalid component mask for %1.</translation></message>
        <message><source>计算掩膜</source><translation>Calculate masks</translation></message>
        <message><source>重置掩膜</source><translation>Reset Masks</translation></message>
        <message><source>原始 ROI 区域</source><translation>Original ROI regions</translation></message>
        <message><source>清除当前掩膜并恢复载入的原始 ROI 区域。</source><translation>Clear the current masks and restore the originally loaded ROI regions.</translation></message>
        <message><source>已重置掩膜，当前使用原始 ROI。可点击下一步计算弹性标定。</source><translation>Masks reset. The original ROIs are active. Click Next to fit the elastic peaks.</translation></message>
        <message><source>当前使用原始 ROI。点击「计算掩膜」应用修改后的参数。</source><translation>The original ROIs are active. Click Calculate masks to apply the revised settings.</translation></message>
        <message><source>使用当前像素掩膜参数重新计算，替换谱分解掩膜。</source><translation>Calculate masks with the current pixel mask settings and replace any spectral masks.</translation></message>
        <message><source>已应用参数掩膜。可点击下一步计算弹性标定。</source><translation>Parameter-based masks applied. Click Next to fit the elastic peaks.</translation></message>
        <message><source>当前使用谱分解掩膜。</source><translation>Spectral masks are active.</translation></message>
        <message><source>像素掩膜参数已修改。点击「计算掩膜」应用。</source><translation>Pixel mask settings changed. Click Calculate masks to apply them.</translation></message>
        <message><source>当前使用谱分解掩膜。点击「计算掩膜」应用修改后的参数。</source><translation>Spectral masks are active. Click Calculate masks to apply the revised settings.</translation></message>
        <message><source>已应用 %1 个晶体的谱分解掩膜。像素掩膜参数暂停生效。</source><translation>Applied spectral masks to %1 crystals. Pixel mask settings are inactive.</translation></message>
        <message><source>已清除谱分解掩膜。点击「计算掩膜」应用参数掩膜。</source><translation>Spectral masks cleared. Click Calculate masks to apply parameter-based masks.</translation></message>
        <message><source>已取消。</source><translation>Cancelled.</translation></message>
        <message><source>请先计算掩膜。</source><translation>Calculate masks first.</translation></message>
        <message><source>点击下一步计算掩膜。</source><translation>Click Next to calculate masks.</translation></message>
        <message>
            <source>像素谱分解…</source>
            <translation>Pixel spectral decomposition…</translation>
        </message>
        <message>
            <source>清除此晶体谱掩膜</source>
            <translation>Clear crystal spectral mask</translation>
        </message>
        <message>
            <source>请在表中选择已经应用谱掩膜的晶体。</source>
            <translation>Select a crystal with an applied spectral mask in the table.</translation>
        </message>
        <message>
            <source>像素谱分解</source>
            <translation>Pixel spectral decomposition</translation>
        </message>
        <message>
            <source>请先载入初始 ROI。</source>
            <translation>Load an initial ROI first.</translation>
        </message>
        <message>
            <source>%1 已应用谱掩膜，保留 %2 个像素。请重新标定并提取 XRS。</source>
            <translation>Spectral mask applied to %1 with %2 retained pixels. Recalibrate and extract XRS.</translation>
        </message>
        <message>
            <source>谱学处理 — XRI</source>
            <translation>Spectroscopy — XRI</translation>
        </message>
        <message>
            <source>弹性标定完成：%1 / %2 个有效 ROI 通过拟合，重叠像素 %3。可在拟合表中查看未通过原因。</source>
            <translation>Elastic calibration complete: %1 of %2 valid ROIs passed the fit. Overlapping pixels: %3. See the fit table for rejection reasons.</translation>
        </message>
        <message>
            <source>提取完成：%1 个扫描，修复 %2 个 I0 异常点及对应探测器帧。</source>
            <translation>Extraction complete: %1 scans. Repaired %2 I0 glitches and the corresponding detector frames.</translation>
        </message>
        <message>
            <source>叠加完成：%1 个晶体，%2 个能量点，范围 %3 至 %4 eV。多扫描与晶体均求和。</source>
            <translation>Combination complete: %1 crystals, %2 energy points, %3 to %4 eV. Counts are summed across scans and crystals.</translation>
        </message>
        <message>
            <source>弹性参考与共用 ROI</source>
            <translation>Elastic reference and shared ROIs</translation>
        </message>
        <message>
            <source>选择…</source>
            <translation>Select…</translation>
        </message>
        <message>
            <source>弹性扫描</source>
            <translation>Elastic scan</translation>
        </message>
        <message>
            <source>选择弹性扫描</source>
            <translation>Select Elastic Scan</translation>
        </message>
        <message>
            <source>载入 ROI…</source>
            <translation>Load ROI…</translation>
        </message>
        <message>
            <source>载入已有方案…</source>
            <translation>Load existing configuration…</translation>
        </message>
        <message>
            <source>保存当前配置…</source>
            <translation>Save current configuration…</translation>
        </message>
        <message>
            <source>载入已有方案</source>
            <translation>Load existing configuration</translation>
        </message>
        <message>
            <source>保存谱学配置</source>
            <translation>Save spectroscopy configuration</translation>
        </message>
        <message>
            <source>请选择有效的 XRI 谱学配置 JSON。</source>
            <translation>Select a valid XRI spectroscopy configuration JSON file.</translation>
        </message>
        <message>
            <source>谱学配置字段无效：%1</source>
            <translation>Invalid spectroscopy configuration field: %1</translation>
        </message>
        <message>
            <source>已载入方案 %1。请核对文件路径，然后重新计算。</source>
            <translation>Loaded %1. Check the input paths, then run the calculation again.</translation>
        </message>
        <message>
            <source>配置已保存：%1</source>
            <translation>Configuration saved: %1</translation>
        </message>
        <message>
            <source>选取 ROI…</source>
            <translation>Select ROIs…</translation>
        </message>
        <message>
            <source>ROI 方案</source>
            <translation>ROI scheme</translation>
        </message>
        <message>
            <source>载入共用 ROI 方案</source>
            <translation>Load Shared ROI Scheme</translation>
        </message>
        <message>
            <source>请先选择弹性扫描。</source>
            <translation>Select an elastic scan first.</translation>
        </message>
        <message>
            <source>谱学数据处理</source>
            <translation>Spectroscopy data processing</translation>
        </message>
        <message>
            <source>能量与入射光强</source>
            <translation>Energy and incident-beam intensity</translation>
        </message>
        <message>
            <source>弹性能量 / keV</source>
            <translation>Elastic energy / keV</translation>
        </message>
        <message>
            <source>XRS 能量 / keV</source>
            <translation>XRS energy / keV</translation>
        </message>
        <message>
            <source>弹性 I0</source>
            <translation>Elastic I0</translation>
        </message>
        <message>
            <source>XRS I0</source>
            <translation>XRS I0</translation>
        </message>
        <message>
            <source>弹性谱除以 |I0|</source>
            <translation>Divide elastic spectra by |I0|</translation>
        </message>
        <message>
            <source>XRS 谱除以 |I0|</source>
            <translation>Divide XRS spectra by |I0|</translation>
        </message>
        <message>
            <source>修复glitch与对应帧（邻点比例 &lt; 0.7）</source>
            <translation>Repair glitches and corresponding frames (neighbor ratio &lt; 0.7)</translation>
        </message>
        <message>
            <source>高级</source>
            <translation>Advanced</translation>
        </message>
        <message>
            <source>ROI 与像素掩膜</source>
            <translation>ROIs and pixel masks</translation>
        </message>
        <message>
            <source>按参数筛选像素</source>
            <translation>Filter pixels by mask settings</translation>
        </message>
        <message>
            <source>在原 ROI 内寻找峰值并重定位</source>
            <translation>Find the peak within the original ROI and recenter</translation>
        </message>
        <message>
            <source>从所有涉及的 ROI 剔除重叠像素</source>
            <translation>Remove shared pixels from all overlapping ROIs</translation>
        </message>
        <message>
            <source>阈值 / ROI 最大值</source>
            <translation>Threshold / ROI maximum</translation>
        </message>
        <message>
            <source>自动 ROI 边长 / pixel</source>
            <translation>Automatic ROI side length / pixels</translation>
        </message>
        <message>
            <source>弹性峰拟合与质量阈值</source>
            <translation>Elastic peak fitting and quality thresholds</translation>
        </message>
        <message>
            <source>峰形 + 常数背景</source>
            <translation>Peak shape + constant background</translation>
        </message>
        <message>
            <source>中心下限 / keV</source>
            <translation>Minimum center / keV</translation>
        </message>
        <message>
            <source>中心上限 / keV</source>
            <translation>Maximum center / keV</translation>
        </message>
        <message>
            <source>最大 FWHM / eV</source>
            <translation>Maximum FWHM / eV</translation>
        </message>
        <message>
            <source>最小 R²</source>
            <translation>Minimum R²</translation>
        </message>
        <message>
            <source>XRS 扫描（勾选参与本次提取的文件）</source>
            <translation>XRS scans (check files to include)</translation>
        </message>
        <message>
            <source>添加扫描…</source>
            <translation>Add Scans…</translation>
        </message>
        <message>
            <source>添加扫描</source>
            <translation>Add Scans</translation>
        </message>
        <message>
            <source>从数据浏览器多选…</source>
            <translation>Select Files from the Data Browser…</translation>
        </message>
        <message>
            <source>从磁盘选择扫描…</source>
            <translation>Select Scans from Disk…</translation>
        </message>
        <message>
            <source>从数据浏览器添加扫描</source>
            <translation>Add Scans from the Data Browser</translation>
        </message>
        <message>
            <source>勾选所选扫描</source>
            <translation>Check Selected Scans</translation>
        </message>
        <message>
            <source>取消勾选所选扫描</source>
            <translation>Uncheck Selected Scans</translation>
        </message>
        <message>
            <source>添加所选扫描</source>
            <translation>Add Selected Scans</translation>
        </message>
        <message>
            <source>移除选中</source>
            <translation>Remove Selected</translation>
        </message>
        <message>
            <source>支持多个 scan 文件。取消勾选可剔除整次扫描。grid_scan 使用成像流程。所有计算读取原文件，不修改源数据。</source>
            <translation>Multiple scan files are supported. Uncheck a file to exclude the entire scan. Use Imaging for grid_scan. All calculations read the original files without modifying them.</translation>
        </message>
        <message>
            <source>添加全部已导入的 scan 文件</source>
            <translation>Add All Open scan Files</translation>
        </message>
        <message>
            <source>选择磁盘上的其他文件…</source>
            <translation>Choose a different file…</translation>
        </message>
        <message>
            <source>添加 XRS 扫描</source>
            <translation>Add XRS Scans</translation>
        </message>
        <message>
            <source>1 数据与 ROI</source>
            <translation>1 Data and ROI</translation>
        </message>
        <message>
            <source>预览</source>
            <translation>Preview</translation>
        </message>
        <message>
            <source>弹性叠加图</source>
            <translation>Summed elastic image</translation>
        </message>
        <message>
            <source>最终像素掩膜</source>
            <translation>Final pixel mask</translation>
        </message>
        <message>
            <source>signed log1p 显示</source>
            <translation>Signed log1p display</translation>
        </message>
        <message>
            <source>像素掩膜参数</source>
            <translation>Pixel mask settings</translation>
        </message>
        <message>
            <source>保存调整后 ROI…</source>
            <translation>Save Adjusted ROIs…</translation>
        </message>
        <message>
            <source>晶体</source>
            <translation>Crystal</translation>
        </message>
        <message>
            <source>ΔX</source>
            <translation>ΔX</translation>
        </message>
        <message>
            <source>ΔY</source>
            <translation>ΔY</translation>
        </message>
        <message>
            <source>扩 X</source>
            <translation>Expand X</translation>
        </message>
        <message>
            <source>扩 Y</source>
            <translation>Expand Y</translation>
        </message>
        <message>
            <source>2 掩膜与谱分辨</source>
            <translation>2 Masks and Spectral Discrimination</translation>
        </message>
        <message>
            <source>请先完成弹性标定。</source>
            <translation>Complete elastic calibration first.</translation>
        </message>
        <message>
            <source>保存调整后 ROI</source>
            <translation>Save Adjusted ROIs</translation>
        </message>
        <message>
            <source>ROI 保存失败。</source>
            <translation>Could not save the ROIs.</translation>
        </message>
        <message>
            <source>已保存调整后 ROI：%1</source>
            <translation>Adjusted ROIs saved: %1</translation>
        </message>
        <message>
            <source>所选晶体：原 ROI / 掩膜 / 拟合</source>
            <translation>Selected crystal: original ROI / mask / fit</translation>
        </message>
        <message>
            <source>全部合格晶体：弹性零点对齐</source>
            <translation>All accepted crystals: elastic zero alignment</translation>
        </message>
        <message>
            <source>峰形拟合与质量阈值</source>
            <translation>Peak fit and quality thresholds</translation>
        </message>
        <message>
            <source>像素 / 掩膜</source>
            <translation>Pixels / mask</translation>
        </message>
        <message>
            <source>中心 / eV</source>
            <translation>Center / eV</translation>
        </message>
        <message>
            <source>FWHM / eV</source>
            <translation>FWHM / eV</translation>
        </message>
        <message>
            <source>拟合</source>
            <translation>Fit</translation>
        </message>
        <message>
            <source>原因</source>
            <translation>Reason</translation>
        </message>
        <message>
            <source>3 弹性标定</source>
            <translation>3 Elastic Calibration</translation>
        </message>
        <message>
            <source>扫描</source>
            <translation>Scan</translation>
        </message>
        <message>
            <source>4 XRS 与 I0</source>
            <translation>4 XRS and I0</translation>
        </message>
        <message>
            <source>散射几何</source>
            <translation>Scattering geometry</translation>
        </message>
        <message>
            <source>从弹性参考读取</source>
            <translation>Read from elastic reference</translation>
        </message>
        <message>
            <source>从首个 XRS 扫描读取</source>
            <translation>Read from first XRS scan</translation>
        </message>
        <message>
            <source>手动角度（degree）</source>
            <translation>Manual angles (degrees)</translation>
        </message>
        <message>
            <source>模组角度</source>
            <translation>Module angles</translation>
        </message>
        <message>
            <source>晶体口径 / mm</source>
            <translation>Crystal aperture / mm</translation>
        </message>
        <message>
            <source>样品距离 / mm</source>
            <translation>Sample distance / mm</translation>
        </message>
        <message>
            <source>晶体间隔 / degree</source>
            <translation>Crystal separation / degrees</translation>
        </message>
        <message>
            <source>筛选与插值</source>
            <translation>Filtering and interpolation</translation>
        </message>
        <message>
            <source>Q 下限 / Å⁻¹</source>
            <translation>Minimum Q / Å⁻¹</translation>
        </message>
        <message>
            <source>Q 上限 / Å⁻¹</source>
            <translation>Maximum Q / Å⁻¹</translation>
        </message>
        <message>
            <source>能量步长 / eV</source>
            <translation>Energy step / eV</translation>
        </message>
        <message>
            <source>纳入选中</source>
            <translation>Include Selected</translation>
        </message>
        <message>
            <source>排除选中</source>
            <translation>Exclude Selected</translation>
        </message>
        <message>
            <source>Q 均值 / Å⁻¹</source>
            <translation>Mean Q / Å⁻¹</translation>
        </message>
        <message>
            <source>dQ 均值 / Å⁻¹</source>
            <translation>Mean dQ / Å⁻¹</translation>
        </message>
        <message>
            <source>Q 变化</source>
            <translation>Q variation</translation>
        </message>
        <message>
            <source>dQ 变化</source>
            <translation>dQ variation</translation>
        </message>
        <message>
            <source>叠加</source>
            <translation>Sum</translation>
        </message>
        <message>
            <source>5 原始谱结果</source>
            <translation>5 Raw Spectra</translation>
        </message>
        <message>
            <source>6 Compton 峰分析</source>
            <translation>6 Compton Peak Analysis</translation>
        </message>
        <message>
            <source>7 背景分析</source>
            <translation>7 Background Analysis</translation>
        </message>
        <message>
            <source>8 近边结构结果分析</source>
            <translation>8 Near-Edge Structure Results</translation>
        </message>
        <message>
            <source>选择弹性扫描，载入共用 ROI 方案，然后开始弹性标定。</source>
            <translation>Select an elastic scan and load a shared ROI scheme, then start elastic calibration.</translation>
        </message>
        <message>
            <source>计算弹性标定</source>
            <translation>Run Elastic Calibration</translation>
        </message>
        <message>
            <source>提取 XRS</source>
            <translation>Extract XRS</translation>
        </message>
        <message>
            <source>计算 Q 并叠加</source>
            <translation>Calculate Q and Sum</translation>
        </message>
        <message>
            <source>保存谱学结果…</source>
            <translation>Save Spectroscopy Results…</translation>
        </message>
        <message><source>各晶体另存文本</source><translation>Export Individual Crystal Text Files</translation></message>
        <message>
            <source>取消计算</source>
            <translation>Cancel Processing</translation>
        </message>
        <message>
            <source>上一步</source>
            <translation>Previous</translation>
        </message>
        <message>
            <source>下一步</source>
            <translation>Next</translation>
        </message>
        <message>
            <source>关闭</source>
            <translation>Close</translation>
        </message>
        <message>
            <source>正在取消，等待当前帧读取结束…</source>
            <translation>Canceling after the current frame read…</translation>
        </message>
        <message>
            <source>ROI 修正必须为整数，偏移范围 ±2048，扩展范围 0 至 2048。</source>
            <translation>ROI adjustments must be integers. Shifts range from −2048 to 2048, and expansions from 0 to 2048.</translation>
        </message>
        <message>
            <source>弹性参数或 ROI 已变更，请重新标定。</source>
            <translation>Elastic settings or ROIs have changed. Recalibrate.</translation>
        </message>
        <message>
            <source>XRS 扫描或归一化参数已变更，请重新提取。</source>
            <translation>XRS scans or normalization settings have changed. Extract again.</translation>
        </message>
        <message>
            <source>叠加条件已变更，请重新计算 Q 并叠加。</source>
            <translation>Combination settings have changed. Recalculate Q and sum again.</translation>
        </message>
        <message>
            <source>有效 %1 · 失效 %2 · 待设置 %3 / 75</source>
            <translation>%1 valid · %2 invalid · %3 unassigned / 75</translation>
        </message>
        <message>
            <source>已载入 ROI：%1；待设置的晶体须先框选或标记失效。</source>
            <translation>Loaded ROIs: %1. Draw or mark invalid the unassigned crystals first.</translation>
        </message>
        <message>
            <source>弹性文件不存在。</source>
            <translation>The elastic file does not exist.</translation>
        </message>
        <message>
            <source>此弹性文件尚无 ROI 草稿。请载入已有方案，或使用“选取 ROI”。</source>
            <translation>There is no ROI draft for this elastic file. Load a scheme or use Select ROIs.</translation>
        </message>
        <message>
            <source>请按顺序完成前面的处理步骤。</source>
            <translation>Complete the preceding steps in order.</translation>
        </message>
        <message>
            <source>请先在“文件与参数”中添加并勾选 XRS 扫描。</source>
            <translation>Add and check XRS scans on the Files and Settings page first.</translation>
        </message>
        <message>
            <source>正在计算，可取消…</source>
            <translation>Processing. You can cancel…</translation>
        </message>
        <message>
            <source>合格</source>
            <translation>Accepted</translation>
        </message>
        <message>
            <source>未通过</source>
            <translation>Rejected</translation>
        </message>
        <message>
            <source>当前 XRS 扫描叠加图</source>
            <translation>Summed image of the current XRS scan</translation>
        </message>
        <message>
            <source>原 ROI</source>
            <translation>Original ROI</translation>
        </message>
        <message>
            <source>像素掩膜</source>
            <translation>Pixel mask</translation>
        </message>
        <message>
            <source> · 弹性峰</source>
            <translation> · Elastic peak</translation>
        </message>
        <message>
            <source>合格晶体 · 弹性零点对齐</source>
            <translation>Accepted crystals · Elastic zero alignment</translation>
        </message>
        <message>
            <source>修复前 |I0|</source>
            <translation>|I0| before repair</translation>
        </message>
        <message>
            <source>修复后 |I0|</source>
            <translation>|I0| after repair</translation>
        </message>
        <message>
            <source>I0 · 异常点 %1 · %2</source>
            <translation>I0 · %1 glitches · %2</translation>
        </message>
        <message>
            <source>未归一化，I0 = 1</source>
            <translation>No normalization, I0 = 1</translation>
        </message>
        <message>
            <source>纳入</source>
            <translation>Included</translation>
        </message>
        <message>
            <source>排除</source>
            <translation>Excluded</translation>
        </message>
        <message>
            <source>总谱与各模组</source>
            <translation>Total and module spectra</translation>
        </message>
        <message><source>总谱</source><translation>Total spectrum</translation></message>
        <message><source>各模组谱</source><translation>All module spectra</translation></message>
        <message><source>%1 模组谱</source><translation>%1 module spectrum</translation></message>
        <message><source>上一条谱</source><translation>Previous spectrum</translation></message>
        <message><source>下一条谱</source><translation>Next spectrum</translation></message>
        <message>
            <source>全部单晶体谱</source>
            <translation>All individual crystal spectra</translation>
        </message>
        <message>
            <source>Total</source>
            <translation>Total</translation>
        </message>
        <message>
            <source>扫描叠加</source>
            <translation>Sum across scans</translation>
        </message>
        <message>
            <source>选择谱学结果的父目录</source>
            <translation>Choose the parent directory for spectroscopy results</translation>
        </message>
        <message>
            <source>已保存谱学结果：%1</source>
            <translation>Saved spectroscopy results: %1</translation>
        </message>
        <message>
            <source>Compton 设置已修改。请重新提取参考，或应用 Full Scan / 拼接宽谱。</source>
            <translation>Compton settings changed. Extract the reference again, apply Full Scan, or splice the wide-range scan.</translation>
        </message>
        <message>
            <source>当前组</source>
            <translation>Group</translation>
        </message>
        <message>
            <source>选择分组</source>
            <translation>Choose group</translation>
        </message>
        <message>
            <source>切换预览谱时保留相同单位的横轴范围</source>
            <translation>Keep the horizontal range when switching spectra with the same X units</translation>
        </message>
        <message>
            <source>固定横轴</source>
            <translation>Lock X</translation>
        </message>
        <message>
            <source>复位当前页的图谱范围</source>
            <translation>Reset all plots on this page</translation>
        </message>
        <message>
            <source>复位</source>
            <translation>Reset</translation>
        </message>
        <message>
            <source>操作与快捷键…</source>
            <translation>Controls and shortcuts…</translation>
        </message>
        <message>
            <source>数据与 ROI</source>
            <translation>Data + ROI</translation>
        </message>
        <message>
            <source>掩膜</source>
            <translation>Masks</translation>
        </message>
        <message>
            <source>弹性标定</source>
            <translation>Elastic</translation>
        </message>
        <message>
            <source>原始谱</source>
            <translation>Raw spectra</translation>
        </message>
        <message>
            <source>背景</source>
            <translation>Background</translation>
        </message>
        <message>
            <source>近边结构</source>
            <translation>Near edge</translation>
        </message>
        <message>
            <source>选择弹性参考扫描</source>
            <translation>Choose an elastic reference</translation>
        </message>
        <message>
            <source>载入方案或选取 ROI</source>
            <translation>Load or select ROIs</translation>
        </message>
        <message>
            <source>数据浏览器中的扫描</source>
            <translation>Scans in the data browser</translation>
        </message>
        <message>
            <source>按文件名筛选扫描</source>
            <translation>Filter scans by filename</translation>
        </message>
        <message>
            <source>单选可设为弹性参考。按 Ctrl 或 Shift 多选后添加到当前组。</source>
            <translation>Pick one elastic reference, or use Ctrl or Shift to add several scans to the group.</translation>
        </message>
        <message>
            <source>设为弹性参考</source>
            <translation>Set elastic reference</translation>
        </message>
        <message>
            <source>返回数据浏览器并保留当前谱学会话</source>
            <translation>Return to the data browser and keep this spectroscopy session</translation>
        </message>
        <message>
            <source>浏览器</source>
            <translation>Browser</translation>
        </message>
        <message>
            <source>联动 I₀</source>
            <translation>Link I₀</translation>
        </message>
        <message>
            <source>两图联动显示入射能量光标和横轴范围，各自保留纵轴范围。</source>
            <translation>Link the cursor and incident energy range on both plots. The Y axes stay independent.</translation>
        </message>
        <message>
            <source>导入扫描…</source>
            <translation>Import scans…</translation>
        </message>
        <message>
            <source>添加到当前组</source>
            <translation>Add to group</translation>
        </message>
        <message>
            <source>勾选参与计算的扫描</source>
            <translation>Check scans to include</translation>
        </message>
        <message>
            <source>全选</source>
            <translation>Check all</translation>
        </message>
        <message>
            <source>全不选</source>
            <translation>Uncheck all</translation>
        </message>
        <message>
            <source>单击 ROI 定位晶体，拖动放大，双击复位。</source>
            <translation>Click an ROI to locate its crystal, drag to zoom, double-click to reset.</translation>
        </message>
        <message>
            <source>所有晶体</source>
            <translation>All crystals</translation>
        </message>
        <message>
            <source>仅合格</source>
            <translation>Accepted only</translation>
        </message>
        <message>
            <source>仅未通过</source>
            <translation>Failed only</translation>
        </message>
        <message>
            <source>只筛选表中显示的行，不改变晶体的纳入状态。</source>
            <translation>Filter the table only. Crystal inclusion is unchanged.</translation>
        </message>
        <message>
            <source>上一晶体</source>
            <translation>Previous crystal</translation>
        </message>
        <message>
            <source>下一晶体</source>
            <translation>Next crystal</translation>
        </message>
        <message>
            <source>结束叠看，返回原谱</source>
            <translation>Exit overlay</translation>
        </message>
        <message>
            <source>晶体表</source>
            <translation>Crystals</translation>
        </message>
        <message>
            <source>叠看所选晶体</source>
            <translation>Overlay selected crystals</translation>
        </message>
        <message>
            <source>按 Ctrl 或 Shift 选择多行。只叠画已纳入的晶体，不改变计算。</source>
            <translation>Select rows with Ctrl or Shift. Only included crystals are shown. The calculation stays unchanged.</translation>
        </message>
        <message>
            <source>切换分组将返回第 1 步，保留每组配置。</source>
            <translation>Switching groups returns to step 1 and keeps each group's settings.</translation>
        </message>
        <message>
            <source>扫描 %1 / %2    有效 ROI %3 / 75</source>
            <translation>Scans %1 / %2    Valid ROIs %3 / 75</translation>
        </message>
        <message>
            <source>样品 %1
弹性参考 %2</source>
            <translation>Sample %1
Elastic reference %2</translation>
        </message>
        <message>
            <source>在「数据与 ROI → 高级」开启测量 Compton。</source>
            <translation>Enable Compton measurements in Data and ROI → Advanced.</translation>
        </message>
        <message>
            <source>先重新计算第 %1 步。</source>
            <translation>Recalculate step %1 first.</translation>
        </message>
        <message>
            <source>正在处理当前组…</source>
            <translation>Processing this group…</translation>
        </message>
        <message>
            <source>在第 1 步新建分组，或载入已有方案。</source>
            <translation>Create a group in step 1 or load a configuration.</translation>
        </message>
        <message>
            <source>参数有变动，请重新计算第 %1 步。</source>
            <translation>Settings changed. Recalculate step %1.</translation>
        </message>
        <message>
            <source>请先在第 1 步选择弹性参考。</source>
            <translation>Choose an elastic scan in step 1.</translation>
        </message>
        <message>
            <source>请载入或补全 ROI 方案。</source>
            <translation>Load or complete the ROI scheme.</translation>
        </message>
        <message>
            <source>提取前请在第 1 步勾选扫描。</source>
            <translation>Check scans in step 1 before extraction.</translation>
        </message>
        <message>
            <source>下一步检查像素掩膜。</source>
            <translation>Next, inspect the pixel masks.</translation>
        </message>
        <message>
            <source>选择晶体，检查对应的探测器区域。</source>
            <translation>Select a crystal to inspect its ROI.</translation>
        </message>
        <message>
            <source>选择晶体，对照拟合和质量阈值。</source>
            <translation>Select a crystal to review the fit.</translation>
        </message>
        <message>
            <source>移动光标，对照同一能量处的 I₀ 和谱线。</source>
            <translation>Move the cursor to compare I₀ and intensity at the same energy.</translation>
        </message>
        <message>
            <source>多选晶体行可叠看谱线。</source>
            <translation>Select crystal rows to overlay spectra.</translation>
        </message>
        <message>
            <source>点击能窗内的十字按钮，在能谱上拖动选区。</source>
            <translation>Click a crosshair, then drag on the energy plot.</translation>
        </message>
        <message>
            <source>保存前请核对当前能区。</source>
            <translation>Check the energy range before saving.</translation>
        </message>
        <message>
            <source>横拖放大，Shift 拖动平移，双击复位。</source>
            <translation>Drag to zoom, Shift-drag to pan, double-click to reset.</translation>
        </message>
        <message>
            <source>扫描列表已更新，仅提取勾选的扫描。</source>
            <translation>Scan list updated. Only checked scans will be extracted.</translation>
        </message>
        <message>
            <source>已载入 ROI 方案 %1</source>
            <translation>Loaded ROI scheme %1</translation>
        </message>
        <message>
            <source>弹性参考</source>
            <translation>Elastic reference</translation>
        </message>
        <message>
            <source>已在当前组</source>
            <translation>Already in this group</translation>
        </message>
        <message>
            <source>导入扫描后可在此分组。网格扫描用于成像，不列在这里。</source>
            <translation>Import scans to group them here. Grid scans are listed in Imaging.</translation>
        </message>
        <message>
            <source>没有匹配的扫描，清空筛选可查看全部。</source>
            <translation>No matching scans. Clear the filter to see all scans.</translation>
        </message>
        <message>
            <source>选中 %1 个，已在当前组 %2 个，可添加 %3 个。</source>
            <translation>%1 selected, %2 already in this group, %3 to add.</translation>
        </message>
        <message>
            <source>没有符合筛选条件的晶体。</source>
            <translation>No crystals match this filter.</translation>
        </message>
        <message>
            <source>    中心 %1 eV    FWHM %2 eV    R² %3</source>
            <translation>    Center %1 eV    FWHM %2 eV    R² %3</translation>
        </message>
        <message>
            <source>%1 个合格晶体，按各自弹性零点对齐。</source>
            <translation>%1 accepted crystals aligned to their elastic centers.</translation>
        </message>
        <message>
            <source>所选晶体 · %1 条谱</source>
            <translation>Selected crystals · %1 spectra</translation>
        </message>
        <message>
            <source>这是单台探测器的光斑报告。请在“自动识别 ROI”中载入两台的报告，确认全部晶体后保存通用 ROI。</source>
            <translation>This spot report covers one detector. In Automatic ROI, load both reports, confirm all crystals and save a shared ROI file.</translation>
        </message>
        <message>
            <source>重复、跳步或反向只报警。保留逐帧数据，插值前按能量排序并平均同一扫描的同能量强度。</source>
            <translation>Repeats, possible gaps and reversals trigger warnings. Frames are preserved. Interpolation sorts by energy and averages signals at identical energies within each scan.</translation>
        </message>
        <message>
            <source>没有晶体通过标定，请核对弹性参考与样品扫描是否选反，并检查 ROI 和拟合范围。</source>
            <translation>No crystal passed calibration. Check whether the elastic reference and sample scans are swapped. Verify the ROIs and fit range.</translation>
        </message>
        <message>
            <source>原始帧索引不变</source>
            <translation>Original frame indices retained</translation>
        </message>
    </context>
    <context>
        <name>SpectrumPlot</name>
        <message>
            <source>复制高清谱图</source>
            <translation>Copy high-resolution figure</translation>
        </message>
        <message>
            <source>导出谱图为 PNG…</source>
            <translation>Export figure as PNG…</translation>
        </message>
        <message>
            <source>导出矢量谱图为 PDF…</source>
            <translation>Export vector figure as PDF…</translation>
        </message>
        <message>
            <source>已复制高清谱图</source>
            <translation>High-resolution figure copied</translation>
        </message>
        <message>
            <source>无法生成谱图。</source>
            <translation>Unable to render the figure.</translation>
        </message>
        <message>
            <source>请选择扩展名为 .%1 的文件。</source>
            <translation>Choose a file with the .%1 extension.</translation>
        </message>
        <message>
            <source>按当前能区适配纵轴</source>
            <translation>Fit Y to visible X range</translation>
        </message>
        <message>
            <source>显示全部曲线</source>
            <translation>Show all curves</translation>
        </message>
        <message>
            <source>扣后谱单独显示</source>
            <translation>Separate background-subtracted spectrum</translation>
        </message>
        <message>
            <source>折线采样标记</source>
            <translation>Sample markers on lines</translation>
        </message>
        <message>
            <source>随点距自动显示</source>
            <translation>Automatic by point spacing</translation>
        </message>
        <message>
            <source>显示全部标记</source>
            <translation>Show all markers</translation>
        </message>
        <message>
            <source>仅显示折线</source>
            <translation>Lines only</translation>
        </message>
        <message>
            <source>上下两图共用横轴，各自适配纵轴。也可切换到同一坐标系叠加。</source>
            <translation>Use a shared X axis and independent Y scales, or overlay on one scale.</translation>
        </message>
        <message>
            <source>显示全部</source>
            <translation>Show all</translation>
        </message>
        <message>
            <source>恢复全部曲线 (Esc)</source>
            <translation>Show all curves (Esc)</translation>
        </message>
        <message>
            <source>上一组图例</source>
            <translation>Previous legend page</translation>
        </message>
        <message>
            <source>下一组图例</source>
            <translation>Next legend page</translation>
        </message>
        <message>
            <source>叠加显示</source>
            <translation>Overlay</translation>
        </message>
        <message>
            <source>分开显示</source>
            <translation>Split view</translation>
        </message>
        <message>
            <source>独立纵轴</source>
            <translation>Separate Y scale</translation>
        </message>
        <message>
            <source>%1 · 没有有效数据</source>
            <translation>%1 · No valid data</translation>
        </message>
        <message>
            <source>%1
悬停高亮，单击单独查看，再次单击恢复。</source>
            <translation>%1
Hover to highlight. Click to isolate or restore.</translation>
        </message>
        <message>
            <source>另有 %1 条曲线</source>
            <translation>%1 more curves</translation>
        </message>
        <message>
            <source>复位坐标范围</source>
            <translation>Reset Axis Limits</translation>
        </message>
        <message>
            <source>主刻度网格</source>
            <translation>Major Grid Lines</translation>
        </message>
        <message>
            <source>次刻度</source>
            <translation>Minor Ticks</translation>
        </message>
        <message>
            <source>所选晶体没有有效曲线</source>
            <translation>No valid curve for the selected crystal</translation>
        </message>
        <message>
            <source>从图中选择%1</source>
            <translation>Pick %1 from the plot</translation>
        </message>
        <message>
            <source>在能谱上横向拖动选区，Ctrl 拖动追加一段，Esc 取消</source>
            <translation>Drag on the energy plot. Ctrl-drag to append a range. Press Esc to cancel.</translation>
        </message>
        <message>
            <source>%1    %2 至 %3 eV</source>
            <translation>%1    %2 to %3 eV</translation>
        </message>
        <message>
            <source>%1 · 拖动框选，Ctrl 追加，Esc 取消</source>
            <translation>%1 · Drag to select, Ctrl to append, Esc to cancel</translation>
        </message>
        <message>
            <source>显示图例</source>
            <translation>Show legend</translation>
        </message>
    </context>
    <context>
        <name>SpectrumProcessing</name>
        <message>
            <source>读取原始宽谱前，请先完成第 3 步弹性标定。</source>
            <translation>Complete elastic calibration in step 3 before loading a raw wide scan.</translation>
        </message>
        <message>
            <source>原始宽谱没有通过当前 ROI 和弹性标定的晶体。</source>
            <translation>The raw wide scan has no crystals that pass the current ROI and elastic calibration.</translation>
        </message>
        <message>
            <source>数据处理已取消。</source>
            <translation>Processing canceled.</translation>
        </message>
        <message>
            <source>能量转移数据须为含 2 至 200000 点的一维数值数组。</source>
            <translation>Energy-transfer data must be a one-dimensional numeric array with 2 to 200,000 points.</translation>
        </message>
        <message>
            <source>强度矩阵的维度须与所选排列、能量轴和晶体标签数量匹配。</source>
            <translation>The intensity matrix dimensions must match the selected layout, the energy axis, and the number of crystal labels.</translation>
        </message>
        <message>
            <source>请指定强度单位。</source>
            <translation>Specify the intensity unit.</translation>
        </message>
        <message>
            <source>能量轴含非有限值。</source>
            <translation>The energy axis contains nonfinite values.</translation>
        </message>
        <message>
            <source>能量轴须严格单调，且同一文件内的能量点不可重复。</source>
            <translation>The energy axis must be strictly monotonic, without duplicate energies in a file.</translation>
        </message>
        <message>
            <source>晶体标签须非空且唯一：%1</source>
            <translation>Crystal labels must be nonempty and unique: %1</translation>
        </message>
        <message>
            <source>晶体 %1 的强度含无穷值。</source>
            <translation>The intensity for crystal %1 contains infinite values.</translation>
        </message>
        <message>
            <source>晶体几何数据集长度不匹配：%1</source>
            <translation>Crystal geometry dataset length mismatch: %1</translation>
        </message>
        <message>
            <source>拼接文件中的宽谱或来源索引维度不匹配。</source>
            <translation>The wide-range spectrum or source index dimensions in the stitched file do not match.</translation>
        </message>
        <message>
            <source>拼接文件的来源索引无效。</source>
            <translation>Invalid source index in the stitched file.</translation>
        </message>
        <message>
            <source>请选择含 Energy Transfer (eV) 的逐晶体 *_all_data.txt。</source>
            <translation>Select a per-crystal *_all_data.txt file containing Energy Transfer (eV).</translation>
        </message>
        <message>
            <source>强度表含重复晶体标签：%1</source>
            <translation>Duplicate crystal label in the intensity table: %1</translation>
        </message>
        <message>
            <source>逐晶体强度列数量无效。</source>
            <translation>Invalid number of per-crystal intensity columns.</translation>
        </message>
        <message>
            <source>逐晶体表的列数、能量顺序或大小无效。</source>
            <translation>The per-crystal table has an invalid column count, energy order, or size.</translation>
        </message>
        <message>
            <source>晶体 %1 含无法读取的强度。</source>
            <translation>Unreadable intensity for crystal %1.</translation>
        </message>
        <message>
            <source>能量点不足。</source>
            <translation>Too few energy points.</translation>
        </message>
        <message>
            <source>晶体几何表须含 crystal、q_ave（Å⁻¹）和 center（eV）列。</source>
            <translation>The crystal geometry table must contain crystal, q_ave (Å⁻¹), and center (eV) columns.</translation>
        </message>
        <message>
            <source>请先载入康普顿宽谱。</source>
            <translation>Load a wide-range Compton spectrum first.</translation>
        </message>
        <message>
            <source>当前原始谱</source>
            <translation>Current raw spectrum</translation>
        </message>
        <message>
            <source>宽谱与近边谱的强度单位不一致。</source>
            <translation>Intensity units differ between the wide-range and near-edge spectra.</translation>
        </message>
        <message>
            <source>宽谱与近边谱没有同时含有效数据的同名晶体。</source>
            <translation>No crystal has valid data in both the wide and near-edge spectra.</translation>
        </message>
        <message>
            <source>近边能量 %1 eV 与宽谱网格不对齐。请按共同能量网格重新导出。</source>
            <translation>Near-edge energy %1 eV is not aligned with the wide-range grid. Export both on a common energy grid.</translation>
        </message>
        <message>
            <source>多个近边点对应同一宽谱点。</source>
            <translation>Multiple near-edge points map to the same wide-range point.</translation>
        </message>
        <message>
            <source>近边文件在晶体 %1 的能区重叠，请重新选择。</source>
            <translation>The near-edge files overlap in energy for crystal %1. Choose different files.</translation>
        </message>
        <message>
            <source>近边文件没有可替换的同名晶体强度。</source>
            <translation>The near-edge files contain no replaceable intensities with matching crystal names.</translation>
        </message>
        <message>
            <source>请选择谱学 HDF5 文件。</source>
            <translation>Select a spectroscopy HDF5 file.</translation>
        </message>
        <message>
            <source>所选文件的强度单位不一致，请先统一归一化方式。</source>
            <translation>Intensity units differ between files. Normalize them consistently first.</translation>
        </message>
        <message>
            <source>待拼接谱学数据超出内存限制，请分批处理。</source>
            <translation>The spectra exceed the memory limit for stitching. Process them in batches.</translation>
        </message>
        <message>
            <source>拼接后的能量点或晶体数超出支持范围。</source>
            <translation>The stitched result has an unsupported number of energy points or crystals.</translation>
        </message>
        <message>
            <source>所选数据集没有有效晶体强度。</source>
            <translation>The selected dataset has no valid crystal intensities.</translation>
        </message>
        <message>
            <source>缺少可拟合的晶体谱或能量区间。</source>
            <translation>Missing a crystal spectrum or energy range for fitting.</translation>
        </message>
        <message>
            <source>拟合区间的结束值须大于起始值。</source>
            <translation>The end of the fitting range must be greater than its start.</translation>
        </message>
        <message>
            <source>能量范围无效。</source>
            <translation>Invalid energy range.</translation>
        </message>
        <message>
            <source>拟合区间内至少需要 %1 个有效点。</source>
            <translation>The fitting range requires at least %1 valid points.</translation>
        </message>
        <message>
            <source>拟合区间缺少不同的能量点。</source>
            <translation>The fitting range lacks distinct energy points.</translation>
        </message>
        <message>
            <source>多项式背景的阶数、能量轴或拟合能区无效。</source>
            <translation>The polynomial order, energy axis, or fitting range is invalid.</translation>
        </message>
        <message>
            <source>多项式背景在实测能区内超出数值范围。</source>
            <translation>The polynomial background exceeds the numerical range at measured energies.</translation>
        </message>
        <message>
            <source>所选区间没有可辨识的康普顿峰。</source>
            <translation>No identifiable Compton peak in the selected range.</translation>
        </message>
        <message>
            <source>Pearson VII 拟合未收敛或峰高无效。请调整康普顿拟合区间。</source>
            <translation>The Pearson VII fit did not converge or produced an invalid peak height. Adjust the Compton fitting range.</translation>
        </message>
        <message>
            <source>没有可保存的谱学结果。</source>
            <translation>There is no spectroscopy result to save.</translation>
        </message>
        <message>
            <source>输出文件已存在，请使用新文件名。</source>
            <translation>The output file exists. Choose a new filename.</translation>
        </message>
        <message>
            <source>晶体 %1 的强度长度与能量轴不一致。</source>
            <translation>The intensity length for crystal %1 does not match the energy axis.</translation>
        </message>
        <message>
            <source>无法完成 HDF5 文件写入：%1</source>
            <translation>Could not finish writing the HDF5 file: %1</translation>
        </message>
        <message>
            <source>无法完成文本文件写入：%1</source>
            <translation>Could not finish writing the text file: %1</translation>
        </message>
        <message>
            <source>无法解析 processing_json，无法确认透过率校正状态。</source>
            <translation>Cannot read processing_json to verify whether transmission was already corrected.</translation>
        </message>
        <message>
            <source>输入谱已做透过率校正，请清空透过率表或重新载入未校正的谱。</source>
            <translation>Transmission correction was already applied. Clear the transmission table or load an uncorrected spectrum.</translation>
        </message>
        <message>
            <source>请使用 UTF-8 制表符分隔的透过率表。</source>
            <translation>Use a tab-separated UTF-8 transmission table.</translation>
        </message>
        <message>
            <source>透过率表首列须为 loss_eV，后接 all 或逐晶体列。</source>
            <translation>The transmission table must start with loss_eV, followed by all or one column per crystal.</translation>
        </message>
        <message>
            <source>透过率表列名须唯一且非空，all 不能与晶体列混用。</source>
            <translation>Transmission column names must be unique and nonempty. Use either all or individual crystal columns.</translation>
        </message>
        <message>
            <source>透过率表第 %1 行的列数、能损顺序或数据量无效。</source>
            <translation>Check the column count, energy loss order and data size in row %1 of the transmission table.</translation>
        </message>
        <message>
            <source>透过率表第 %1 行的 %2 须为有限正数。</source>
            <translation>The value for %2 in row %1 of the transmission table must be finite and positive.</translation>
        </message>
        <message>
            <source>透过率表至少需要两个严格递增的能损点。</source>
            <translation>The transmission table requires at least two energy loss values in strictly increasing order.</translation>
        </message>
        <message>
            <source>透过率表缺少晶体 %1。</source>
            <translation>Crystal %1 is missing from the transmission table.</translation>
        </message>
        <message>
            <source>透过率表未覆盖晶体 %1 的能损 %2 eV，禁止外推。</source>
            <translation>The transmission table does not cover %2 eV for crystal %1. Extrapolation is disabled.</translation>
        </message>
        <message>
            <source>晶体 %1 的透过率校正结果超出数值范围。</source>
            <translation>The transmission-corrected intensity of crystal %1 is outside the numeric range.</translation>
        </message>
        <message>
            <source>价电子参考轮廓长度与动量轴不一致。</source>
            <translation>The valence reference profile and momentum axis have different lengths.</translation>
        </message>
    </context>
    <context>
        <name>SpectrumProcessingPage</name>
        <message>
            <source> · 含第 4 步空气扣除</source>
            <translation> · Includes step 4 air correction</translation>
        </message>
        <message>
            <source>此晶体保留了空气扣除前的谱。</source>
            <translation>Air was retained for this crystal.</translation>
        </message>
        <message>
            <source>此晶体已做空气扣除。</source>
            <translation>Air was subtracted for this crystal.</translation>
        </message>
        <message><source>收起参数面板</source><translation>Collapse parameters</translation></message>
        <message><source>展开参数面板</source><translation>Expand parameters</translation></message>
        <message><source>使用 Full Scan</source><translation>Use Full Scan</translation></message>
        <message><source>已使用 Full Scan 作为背景分析输入。</source><translation>Full Scan is now the input for background analysis.</translation></message>
        <message><source>总谱与各模组</source><translation>Total and module spectra</translation></message>
        <message><source>各模组谱</source><translation>All module spectra</translation></message>
        <message><source>全部单晶体谱</source><translation>All individual crystal spectra</translation></message>
        <message><source>Total</source><translation>Total</translation></message>
        <message>
            <source>使用原谱</source>
            <translation>Use original spectra</translation>
        </message>
        <message>
            <source>原谱</source>
            <translation>Original spectrum</translation>
        </message>
        <message>
            <source>点击「使用原谱」将第 5 步全部 %1 条单晶体原谱直接导入第 8 步。</source>
            <translation>Click “Use original spectra” to import all %1 single-crystal spectra from step 5 directly into step 8.</translation>
        </message>
        <message>
            <source>已导入第 5 步全部 %1 条单晶体原谱。</source>
            <translation>Imported all %1 original single-crystal spectra from step 5.</translation>
        </message>
        <message>
            <source>上一条谱</source>
            <translation>Previous spectrum</translation>
        </message>
        <message>
            <source>下一条谱</source>
            <translation>Next spectrum</translation>
        </message>
        <message>
            <source>按模组选…</source>
            <translation>By Module…</translation>
        </message>
        <message>
            <source>全选</source>
            <translation>Select All</translation>
        </message>
        <message>
            <source>反选</source>
            <translation>Invert Selection</translation>
        </message>
        <message>
            <source>按模组选择批量目标</source>
            <translation>Select Batch Targets by Module</translation>
        </message>
        <message>
            <source>%1 · %2 条谱</source>
            <translation>%1 · %2 spectra</translation>
        </message>
        <message>
            <source>处理对象</source>
            <translation>Analysis scope</translation>
        </message>
        <message>
            <source>分晶体</source>
            <translation>Per crystal</translation>
        </message>
        <message>
            <source>模组谱</source>
            <translation>Module spectra</translation>
        </message>
        <message>
            <source>保护能区</source>
            <translation>Protected energy ranges</translation>
        </message>
        <message>
            <source>保护能区 / eV</source>
            <translation>Protected ranges / eV</translation>
        </message>
        <message>
            <source>可选，例如 280:310</source>
            <translation>Optional, e.g. 280:310</translation>
        </message>
        <message>
            <source>拟合各项时跳过这里的采样点。多段用逗号分隔。</source>
            <translation>Exclude these points from all fits. Separate ranges with commas.</translation>
        </message>
        <message>
            <source>多项式背景</source>
            <translation>Polynomial background</translation>
        </message>
        <message>
            <source>多项式阶数</source>
            <translation>Polynomial order</translation>
        </message>
        <message>
            <source>HF-core 拟合</source>
            <translation>HF-core fit</translation>
        </message>
        <message>
            <source>Compton 峰拟合背景</source>
            <translation>Compton peak background</translation>
        </message>
        <message>
            <source>非对称函数修正</source>
            <translation>Asymmetry correction</translation>
        </message>
        <message>
            <source>启用</source>
            <translation>Enable</translation>
        </message>
        <message>
            <source>拟合</source>
            <translation>Fit</translation>
        </message>
        <message>
            <source>拟合能区 / eV</source>
            <translation>Fit ranges / eV</translation>
        </message>
        <message>
            <source>起点:终点，多段用逗号分隔</source>
            <translation>Start:end, comma-separated ranges</translation>
        </message>
        <message>
            <source>扣除壳层</source>
            <translation>Shells to subtract</translation>
        </message>
        <message>
            <source>例如 C:1, O:2</source>
            <translation>e.g. C:1, O:2</translation>
        </message>
        <message>
            <source>选壳层…</source>
            <translation>Choose Shells…</translation>
        </message>
        <message>
            <source>编号 1 对应 DABAX 表中的 Shell_1。只填需要扣除的壳层，留出目标壳层。</source>
            <translation>Index 1 corresponds to Shell_1 in the DABAX table. Select background shells and leave the target shell unselected.</translation>
        </message>
        <message>
            <source>选择要扣除的 HF 背景壳层</source>
            <translation>Select HF Background Shells</translation>
        </message>
        <message>
            <source>%1 · 结合能 %2 eV</source>
            <translation>%1 · Binding energy %2 eV</translation>
        </message>
        <message>
            <source>勾选背景壳层，保留要分析的目标壳层。</source>
            <translation>Select the background shells and leave the target shell unselected.</translation>
        </message>
        <message>
            <source>上升宽度 / a.u.</source>
            <translation>Rise width / a.u.</translation>
        </message>
        <message>
            <source>衰减宽度 / a.u.</source>
            <translation>Decay width / a.u.</translation>
        </message>
        <message>
            <source>批量目标</source>
            <translation>Batch targets</translation>
        </message>
        <message>
            <source>批量扣除</source>
            <translation>Batch Subtract</translation>
        </message>
        <message>
            <source>原谱与背景分量</source>
            <translation>Input and background</translation>
        </message>
        <message>
            <source>输入谱已更新，请重新拟合。</source>
            <translation>The input spectrum changed. Fit the background again.</translation>
        </message>
        <message>
            <source>%1 · q %2–%3 Å⁻¹</source>
            <translation>%1 · q %2–%3 Å⁻¹</translation>
        </message>
        <message>
            <source>请先逐项拟合当前预览谱中已启用的背景。</source>
            <translation>Fit each enabled background on the preview spectrum first.</translation>
        </message>
        <message>
            <source>请勾选至少一条要处理的谱。</source>
            <translation>Select at least one spectrum to process.</translation>
        </message>
        <message>
            <source>请填写「%1」的拟合能区。</source>
            <translation>Enter the fit ranges for %1.</translation>
        </message>
        <message>
            <source>正在拟合 %1…</source>
            <translation>Fitting %1…</translation>
        </message>
        <message>
            <source>已拟合 %1。</source>
            <translation>Fitted %1.</translation>
        </message>
        <message>
            <source>正在批量拟合并扣除背景…</source>
            <translation>Fitting and subtracting backgrounds…</translation>
        </message>
        <message>
            <source>批量扣除完成 · 成功 %1 条 · 失败 %2 条</source>
            <translation>Batch subtraction complete · %1 succeeded · %2 failed</translation>
        </message>
        <message>
            <source>q %1 Å⁻¹</source>
            <translation>q %1 Å⁻¹</translation>
        </message>
        <message>
            <source>%1 · R² %2</source>
            <translation>%1 · R² %2</translation>
        </message>
        <message>
            <source> · 峰心 %1 eV · FWHM %2 eV</source>
            <translation> · Center %1 eV · FWHM %2 eV</translation>
        </message>
        <message>
            <source> · 比例 %1</source>
            <translation> · Scale %1</translation>
        </message>
        <message>
            <source>总背景</source>
            <translation>Total background</translation>
        </message>
        <message>
            <source>批量扣除未完成：%1</source>
            <translation>Batch subtraction failed: %1</translation>
        </message>
        <message>
            <source>%1 条谱 · %2 个有效能量点 · 最大采样点 %3 eV，强度 %4</source>
            <translation>%1 spectra · %2 valid samples · Maximum at %3 eV, intensity %4</translation>
        </message>
        <message>
            <source>仅分晶体可用</source>
            <translation>Per-crystal only</translation>
        </message>
        <message>
            <source>已拟合</source>
            <translation>Fitted</translation>
        </message>
        <message>
            <source>待拟合</source>
            <translation>Pending</translation>
        </message>
        <message>
            <source>数据源</source>
            <translation>Data Source</translation>
        </message>
        <message>
            <source>谱线与能区</source>
            <translation>Spectra and Energy Range</translation>
        </message>
        <message>
            <source>预览谱</source>
            <translation>Spectrum</translation>
        </message>
        <message>
            <source>近边谱按扫描次数归一化</source>
            <translation>Average near-edge scans</translation>
        </message>
        <message>
            <source>用第 5 步的叠加强度除以参与叠加的扫描数，并将平均强度用于拼接。</source>
            <translation>Divide the summed intensity from step 5 by the number of scans and use the average for splicing.</translation>
        </message>
        <message>
            <source>近边谱已按 %1 次扫描取平均</source>
            <translation>Near edge averaged over %1 scans</translation>
        </message>
        <message>
            <source>近边谱由 %1 次扫描叠加</source>
            <translation>Near edge summed over %1 scans</translation>
        </message>
        <message>
            <source>限定预览能区</source>
            <translation>Limit Preview Range</translation>
        </message>
        <message>
            <source>能区下限</source>
            <translation>Lower energy limit</translation>
        </message>
        <message>
            <source>能区上限</source>
            <translation>Upper energy limit</translation>
        </message>
        <message>
            <source>总谱</source>
            <translation>Total spectrum</translation>
        </message>
        <message>
            <source>%1 模组谱</source>
            <translation>%1 module spectrum</translation>
        </message>
        <message>
            <source>汇总 %1 个晶体</source>
            <translation>Sum of %1 crystals</translation>
        </message>
        <message>
            <source>能区上限须大于下限。</source>
            <translation>The upper energy limit must exceed the lower limit.</translation>
        </message>
        <message>
            <source>所选能区没有有效宽谱点。</source>
            <translation>No valid wide-scan points in the selected energy range.</translation>
        </message>
        <message>
            <source>所选晶体和能区没有对应的近边谱。</source>
            <translation>There is no matching near-edge spectrum for the selected crystals and energy range.</translation>
        </message>
        <message>
            <source>预览谱或能区已改变，请重新拟合。</source>
            <translation>The preview spectrum or energy range changed. Fit the peak again.</translation>
        </message>
        <message>
            <source>独立测量</source>
            <translation>Separate Scans</translation>
        </message>
        <message>
            <source>ROI 或谱学配置已更新，请重新读取原始宽谱。</source>
            <translation>The ROI or spectroscopy settings changed. Reload the raw wide scan.</translation>
        </message>
        <message>
            <source>选择宽谱文件…</source>
            <translation>Choose Wide-Range Spectrum…</translation>
        </message>
        <message>
            <source>测量方式</source>
            <translation>Acquisition</translation>
        </message>
        <message>
            <source>起点:终点，留空使用宽谱全范围</source>
            <translation>Start:end, or blank for the full wide range</translation>
        </message>
        <message>
            <source>Compton 峰拼接</source>
            <translation>Splice Compton Spectrum</translation>
        </message>
        <message>
            <source>峰拟合能区 / eV</source>
            <translation>Peak fit range / eV</translation>
        </message>
        <message>
            <source>选择 Compton 宽谱文件</source>
            <translation>Select a wide-range Compton spectrum file</translation>
        </message>
        <message>
            <source>峰拟合能区</source>
            <translation>peak fit range</translation>
        </message>
        <message>
            <source>峰拟合请选择一段连续能区。</source>
            <translation>Select a single continuous energy interval for the peak fit.</translation>
        </message>
        <message>
            <source>峰拟合能区内至少需要 8 个实测点。</source>
            <translation>The peak fit requires at least 8 measured points in the selected range.</translation>
        </message>
        <message>
            <source>所选能区的实测峰顶两侧需要有采样点。</source>
            <translation>The selected range must include measured points on both sides of the highest sample.</translation>
        </message>
        <message>
            <source>正在拼接 Compton 宽谱与近边谱…</source>
            <translation>Splicing the Compton and near-edge spectra…</translation>
        </message>
        <message>
            <source>拟合峰的半高点超出实测范围，无法报告峰宽。</source>
            <translation>The fitted half-maximum points extend beyond the measured range.</translation>
        </message>
        <message>
            <source>已完成 Compton 峰拼接。</source>
            <translation>Compton spectrum spliced.</translation>
        </message>
        <message>
            <source>宽谱 %1 至 %2 eV · %3 个点 · 最大间距 %4 eV · 最大采样点 %5 eV</source>
            <translation>Wide range %1 to %2 eV · %3 points · Largest step %4 eV · Highest sample at %5 eV</translation>
        </message>
        <message>
            <source>当前晶体的宽谱没有有效点。</source>
            <translation>The selected crystal has no valid wide-range points.</translation>
        </message>
        <message>
            <source>Compton 宽谱</source>
            <translation>Wide-range Compton spectrum</translation>
        </message>
        <message>
            <source>当前晶体缺少对应的近边谱。</source>
            <translation>No matching near-edge spectrum for this crystal.</translation>
        </message>
        <message>
            <source>近边 %1 至 %2 eV · %3 个点</source>
            <translation>Near edge %1 to %2 eV · %3 points</translation>
        </message>
        <message>
            <source>能区交集 %1 至 %2 eV</source>
            <translation>Overlap %1 to %2 eV</translation>
        </message>
        <message>
            <source>两段能区相离，间隔 %1 eV</source>
            <translation>Disjoint ranges with a %1 eV gap</translation>
        </message>
        <message>
            <source>近边谱</source>
            <translation>Near-edge spectrum</translation>
        </message>
        <message>
            <source>强度单位不同，图中仅显示宽谱。</source>
            <translation>The plot shows the wide-range spectrum only because the intensity units differ.</translation>
        </message>
        <message>
            <source>Pearson VII 拟合</source>
            <translation>Pearson VII fit</translation>
        </message>
        <message>
            <source>拟合峰心 %1 eV · FWHM %2 eV · R² %3</source>
            <translation>Fitted center %1 eV · FWHM %2 eV · R² %3</translation>
        </message>
        <message>
            <source>请先在第 6 步设置 Compton 宽谱参考。</source>
            <translation>Set the Compton reference in step 6 first.</translation>
        </message>
        <message>
            <source>请先在第 5 步生成原始谱或载入外部逐晶体谱。</source>
            <translation>Generate spectra in step 5 or load an external per-crystal spectrum.</translation>
        </message>
        <message>
            <source>用当前原始谱作宽谱</source>
            <translation>Use Current Raw Spectrum as Wide-Range Spectrum</translation>
        </message>
        <message>
            <source>载入康普顿宽谱…</source>
            <translation>Load Wide-Range Compton Spectrum…</translation>
        </message>
        <message>
            <source>选择近边谱并替换…</source>
            <translation>Select and Replace with Near-Edge Spectra…</translation>
        </message>
        <message>
            <source>补充晶体几何…</source>
            <translation>Add Crystal Geometry…</translation>
        </message>
        <message>
            <source>保存拼接 HDF5…</source>
            <translation>Save Stitched HDF5…</translation>
        </message>
        <message>
            <source>能量以 keV 存储</source>
            <translation>Energy is stored in keV</translation>
        </message>
        <message>
            <source>矩阵按 [能量, 晶体] 排列</source>
            <translation>Matrix order is [energy, crystal]</translation>
        </message>
        <message>
            <source>能量转移数据集</source>
            <translation>Energy-transfer dataset</translation>
        </message>
        <message>
            <source>晶体标签数据集</source>
            <translation>Crystal label dataset</translation>
        </message>
        <message>
            <source>强度数据集</source>
            <translation>Intensity dataset</translation>
        </message>
        <message>
            <source>外部文件强度单位</source>
            <translation>External file intensity unit</translation>
        </message>
        <message>
            <source>外部 HDF5 数据集映射</source>
            <translation>External HDF5 dataset mapping</translation>
        </message>
        <message>
            <source>宽谱与近边分开采集时可在此拼接。直接做线性扣除可进入第 7 步。</source>
            <translation>Stitch separately acquired wide-range and near-edge spectra here. For linear subtraction only, proceed to step 7.</translation>
        </message>
        <message>
            <source>预览晶体</source>
            <translation>Preview crystal</translation>
        </message>
        <message>
            <source>背景分析输入</source>
            <translation>Background Analysis Input</translation>
        </message>
        <message>
            <source>输入谱已改变，请重新拼接。</source>
            <translation>The input spectra changed. Splice the spectra again.</translation>
        </message>
        <message>
            <source>拼接结果 · %1 个同名晶体 · %2 个实测能量坐标</source>
            <translation>Spliced spectrum · %1 matching crystals · %2 measured energy coordinates</translation>
        </message>
        <message>
            <source>请选择 Compton 宽谱文件。</source>
            <translation>Select a wide-range Compton spectrum file.</translation>
        </message>
        <message>
            <source>请先在第 5 步生成原始谱。</source>
            <translation>Generate the raw spectra in step 5 first.</translation>
        </message>
        <message>
            <source>请在第 6 步点击「下一步」导入谱。</source>
            <translation>Click Next in step 6 to import a spectrum.</translation>
        </message>
        <message>
            <source>第 6 步 Compton 拼接谱</source>
            <translation>Step 6 spliced Compton spectrum</translation>
        </message>
        <message>
            <source>第 6 步 Full Scan</source>
            <translation>Step 6 Full Scan</translation>
        </message>
        <message>
            <source>%1
%2 个晶体 · %3 个能量点 · %4 至 %5 eV</source>
            <translation>%1
%2 crystals · %3 energy points · %4 to %5 eV</translation>
        </message>
        <message>
            <source>第 5 步原始谱</source>
            <translation>Raw spectra from step 5</translation>
        </message>
        <message>
            <source>外部逐晶体谱</source>
            <translation>External per-crystal spectra</translation>
        </message>
        <message>
            <source>第 6 步宽谱或拼接谱</source>
            <translation>Wide-range or stitched spectra from step 6</translation>
        </message>
        <message>
            <source>输入谱</source>
            <translation>Input spectrum</translation>
        </message>
        <message>
            <source>载入外部逐晶体谱…</source>
            <translation>Load External Per-Crystal Spectra…</translation>
        </message>
        <message>
            <source>载入已处理的 HDF5 或逐晶体文本谱。自定义 HDF5 路径可在第 6 步设置。</source>
            <translation>Load processed HDF5 or per-crystal text spectra. Set custom HDF5 paths in step 6.</translation>
        </message>
        <message>
            <source>全部晶体用线性背底</source>
            <translation>Use a linear background for all crystals</translation>
        </message>
        <message>
            <source>高 q 用康普顿法，低 q 用线性背底</source>
            <translation>Use Compton for high q and a linear background for low q</translation>
        </message>
        <message>
            <source>处理方式</source>
            <translation>Processing method</translation>
        </message>
        <message>
            <source>康普顿背底参数</source>
            <translation>Compton background settings</translation>
        </message>
        <message>
            <source>高 q 最低值 / Å⁻¹</source>
            <translation>Minimum high q / Å⁻¹</translation>
        </message>
        <message>
            <source>按每个晶体的平均动量转移 q 分流。达到阈值的晶体使用康普顿法。</source>
            <translation>Group crystals by mean momentum transfer q. Crystals at or above the threshold use the Compton method.</translation>
        </message>
        <message>
            <source>选择…</source>
            <translation>Select…</translation>
        </message>
        <message>
            <source>HF 壳层表</source>
            <translation>HF shell table</translation>
        </message>
        <message>
            <source>元素及原子计量</source>
            <translation>Elements and stoichiometry</translation>
        </message>
        <message>
            <source>HF 芯谱比例</source>
            <translation>HF core spectrum scale</translation>
        </message>
        <message>
            <source>价电子结合能上限 / eV</source>
            <translation>Maximum valence binding energy / eV</translation>
        </message>
        <message>
            <source>HF 归一化</source>
            <translation>HF normalization</translation>
        </message>
        <message>
            <source>芯谱尾部直线</source>
            <translation>Linear core-tail fit</translation>
        </message>
        <message>
            <source>价电子轮廓拟合</source>
            <translation>Valence-profile fit</translation>
        </message>
        <message>
            <source>高 q 残余直线</source>
            <translation>High-q residual linear fit</translation>
        </message>
        <message>
            <source> / eV</source>
            <translation> / eV</translation>
        </message>
        <message>
            <source>线性背底参数</source>
            <translation>Linear background settings</translation>
        </message>
        <message>
            <source>拟合区间 / eV</source>
            <translation>Fitting range / eV</translation>
        </message>
        <message>
            <source>区间格式为 起点:终点，多段用逗号分隔。初始区间取自参考程序的 NCM 示例，请按实际扫描修改。</source>
            <translation>Enter ranges as start:end, separated by commas. The initial ranges come from the NCM reference example. Adjust them for your scan.</translation>
        </message>
        <message>
            <source>逐晶体扣背底</source>
            <translation>Subtract Background per Crystal</translation>
        </message>
        <message>
            <source>诊断晶体</source>
            <translation>Diagnostic crystal</translation>
        </message>
        <message>
            <source>晶体扣除诊断</source>
            <translation>Per-crystal subtraction diagnostics</translation>
        </message>
        <message>
            <source>高 q 价电子轮廓</source>
            <translation>High-q valence profile</translation>
        </message>
        <message>
            <source>取消分析</source>
            <translation>Cancel Analysis</translation>
        </message>
        <message>
            <source>保存为 HDF5…</source>
            <translation>Save as HDF5…</translation>
        </message>
        <message>
            <source>保存为文本…</source>
            <translation>Save as Text…</translation>
        </message>
        <message>
            <source>谱图设置</source>
            <translation>Plot Settings</translation>
        </message>
        <message>
            <source>谱平滑</source>
            <translation>Spectrum Smoothing</translation>
        </message>
        <message>
            <source>Savitzky–Golay 平滑</source>
            <translation>Savitzky–Golay smoothing</translation>
        </message>
        <message>
            <source>窗口点数（奇数）</source>
            <translation>Window size (odd)</translation>
        </message>
        <message>
            <source>%1 · 平滑</source>
            <translation>%1 · Smoothed</translation>
        </message>
        <message>
            <source>显示内容</source>
            <translation>Display</translation>
        </message>
        <message>
            <source>保存当前能区</source>
            <translation>Export Current Range</translation>
        </message>
        <message>
            <source>保存近边结构结果</source>
            <translation>Save Near-Edge Structure Results</translation>
        </message>
        <message>
            <source>制表符分隔文本 (*.txt *.tsv)</source>
            <translation>Tab-separated text (*.txt *.tsv)</translation>
        </message>
        <message>
            <source>HDF5 (*.h5 *.hdf5)</source>
            <translation>HDF5 (*.h5 *.hdf5)</translation>
        </message>
        <message>
            <source>结果谱</source>
            <translation>Result spectra</translation>
        </message>
        <message>
            <source>能量范围 / eV</source>
            <translation>Energy range / eV</translation>
        </message>
        <message>
            <source>至</source>
            <translation>to</translation>
        </message>
        <message>
            <source>已载入当前原始谱快照。</source>
            <translation>Loaded a snapshot of the current raw spectra.</translation>
        </message>
        <message>
            <source>选择逐晶体康普顿宽谱</source>
            <translation>Select per-crystal wide-range Compton spectra</translation>
        </message>
        <message>
            <source>正在载入宽谱…</source>
            <translation>Loading wide-range spectra…</translation>
        </message>
        <message>
            <source>已载入宽谱 %1。</source>
            <translation>Loaded wide-range spectra %1.</translation>
        </message>
        <message>
            <source>选择要替换宽谱对应能区的近边文件</source>
            <translation>Select near-edge files to replace the corresponding wide-range intervals</translation>
        </message>
        <message>
            <source>正在对齐同名晶体和能量点…</source>
            <translation>Aligning matching crystal names and energies…</translation>
        </message>
        <message>
            <source>已替换 %1 个近边扫描的同名晶体和对应能量点。</source>
            <translation>Replaced matching crystals and energy points from %1 near-edge scans.</translation>
        </message>
        <message>
            <source>正在保存拼接谱…</source>
            <translation>Saving stitched spectra…</translation>
        </message>
        <message>
            <source>已保存拼接谱 %1。</source>
            <translation>Saved stitched spectra %1.</translation>
        </message>
        <message>
            <source>选择宽谱对应的逐晶体 ROI 几何表</source>
            <translation>Select the per-crystal ROI geometry table for the wide-range spectra</translation>
        </message>
        <message>
            <source>正在读取逐晶体几何…</source>
            <translation>Reading per-crystal geometry…</translation>
        </message>
        <message>
            <source>没有匹配到可用的晶体几何记录。</source>
            <translation>No usable crystal geometry records matched.</translation>
        </message>
        <message>
            <source>已更新宽谱和拼接谱的晶体几何。</source>
            <translation>Updated crystal geometry for the wide-range and stitched spectra.</translation>
        </message>
        <message>
            <source>选择 DABAX HF 壳层数据</source>
            <translation>Select DABAX HF shell data</translation>
        </message>
        <message>
            <source>选择外部逐晶体谱</source>
            <translation>Select External Per-Crystal Spectra</translation>
        </message>
        <message>
            <source>正在载入逐晶体谱…</source>
            <translation>Loading per-crystal spectra…</translation>
        </message>
        <message>
            <source>已载入逐晶体谱 %1。</source>
            <translation>Loaded per-crystal spectra %1.</translation>
        </message>
        <message>
            <source>线性拟合区间</source>
            <translation>Linear fitting range</translation>
        </message>
        <message>
            <source>正在逐晶体计算 HF 归一化、价电子轮廓和背底…</source>
            <translation>Calculating HF normalization, valence profiles, and backgrounds per crystal…</translation>
        </message>
        <message>
            <source>正在逐晶体拟合线性背底…</source>
            <translation>Fitting linear backgrounds per crystal…</translation>
        </message>
        <message>
            <source>已处理 %1 个晶体，未生成结果 %2 个。切换晶体可查看原因。</source>
            <translation>Processed %1 crystals. No result for %2. Select a crystal to see why.</translation>
        </message>
        <message>
            <source>正在取消…</source>
            <translation>Canceling…</translation>
        </message>
        <message>
            <source>正在保存近边结构结果…</source>
            <translation>Saving near-edge results…</translation>
        </message>
        <message>
            <source>已保存近边结构结果 %1。</source>
            <translation>Saved near-edge results to %1.</translation>
        </message>
        <message>
            <source>输入谱已更新，请重新扣背底。</source>
            <translation>The input spectra changed. Run background subtraction again.</translation>
        </message>
        <message>
            <source>%1 · %2 · q %3–%4 Å⁻¹</source>
            <translation>%1 · %2 · q %3–%4 Å⁻¹</translation>
        </message>
        <message>
            <source>康普顿</source>
            <translation>Compton</translation>
        </message>
        <message>
            <source>线性</source>
            <translation>Linear</translation>
        </message>
        <message>
            <source>高 q 晶体等权平均</source>
            <translation>Equal-weight mean of high-q crystals</translation>
        </message>
        <message>
            <source>全部晶体等权平均</source>
            <translation>Equal-weight mean of all crystals</translation>
        </message>
        <message>
            <source>低 q 晶体等权平均</source>
            <translation>Equal-weight mean of low-q crystals</translation>
        </message>
        <message>
            <source>已取消。</source>
            <translation>Canceled.</translation>
        </message>
        <message>
            <source>第 %1 项能区</source>
            <translation>Energy range %1</translation>
        </message>
        <message>
            <source>%1 个晶体 · %2 个能量点 · 高 q %3 · 低 q %4 · 缺少 q %5 · 当前晶体替换 %6 点</source>
            <translation>%1 crystals · %2 energy points · High q: %3 · Low q: %4 · Missing q: %5 · Replaced points for this crystal: %6</translation>
        </message>
        <message>
            <source>康普顿宽谱</source>
            <translation>Wide-range Compton spectra</translation>
        </message>
        <message>
            <source>近边替换后的谱</source>
            <translation>Spectra after near-edge replacement</translation>
        </message>
        <message>
            <source> · 宽谱与拼接预览</source>
            <translation> · Wide-range and stitched preview</translation>
        </message>
        <message>
            <source>康普顿法需要在第 6 步载入宽谱，并在这里选择第 6 步的谱。</source>
            <translation>For the Compton method, load wide-range spectra in step 6 and select the step 6 spectra here.</translation>
        </message>
        <message>
            <source>请先在第 5 步生成原始谱、载入外部逐晶体谱，或选择第 6 步的谱。</source>
            <translation>Generate raw spectra in step 5, load external per-crystal spectra, or select the spectra from step 6.</translation>
        </message>
        <message>
            <source>%1 个晶体 · %2 个能量点 · %3 至 %4 eV</source>
            <translation>%1 crystals · %2 energy points · %3 to %4 eV</translation>
        </message>
        <message>
            <source>%1 · q %2 Å⁻¹ · %3</source>
            <translation>%1 · q %2 Å⁻¹ · %3</translation>
        </message>
        <message>
            <source>等待分析</source>
            <translation>Ready for analysis</translation>
        </message>
        <message>
            <source>扣除项</source>
            <translation>Subtracted component</translation>
        </message>
        <message>
            <source>扣除后</source>
            <translation>After subtraction</translation>
        </message>
        <message>
            <source>价电子轮廓</source>
            <translation>Valence profile</translation>
        </message>
        <message>
            <source>HF 芯谱参考</source>
            <translation>HF core-spectrum reference</translation>
        </message>
        <message>
            <source>%1 · q %2 Å⁻¹ · %3 · 拟合 R² %4</source>
            <translation>%1 · q %2 Å⁻¹ · %3 · Fit R² %4</translation>
        </message>
        <message>
            <source>康普顿法</source>
            <translation>Compton method</translation>
        </message>
        <message>
            <source>线性法</source>
            <translation>Linear method</translation>
        </message>
        <message>
            <source> · HF 归一化系数 %1</source>
            <translation> · HF normalization factor %1</translation>
        </message>
        <message>
            <source> · 未参与参考轮廓 %1</source>
            <translation> · Excluded from reference profile: %1</translation>
        </message>
        <message>
            <source>高 q 中位轮廓</source>
            <translation>Median high-q profile</translation>
        </message>
        <message>
            <source>Pearson VII 价电子轮廓</source>
            <translation>Pearson VII valence profile</translation>
        </message>
        <message>
            <source>高 q 参考 · %1 个晶体 · Pearson R² %2</source>
            <translation>High-q reference · %1 crystals · Pearson R² %2</translation>
        </message>
        <message>
            <source>扣背底结果</source>
            <translation>After subtraction</translation>
        </message>
        <message>
            <source>当前能区没有有效结果，请运行扣背底或调整能量范围。</source>
            <translation>No valid result in this range. Run background subtraction or adjust the energy range.</translation>
        </message>
        <message>
            <source>%1 个晶体 · %2 个有效能量点 · 最大采样点 %3 eV，强度 %4</source>
            <translation>%1 crystals · %2 valid energy points · Peak sampled at %3 eV with intensity %4</translation>
        </message>
        <message>
            <source>HF 壳层与组分在「数据与 ROI」中设置。</source>
            <translation>Set HF shells and composition in Data and ROI.</translation>
        </message>
        <message>
            <source>参考输入已变更或计算已取消，请重新提取。</source>
            <translation>The reference input changed or the calculation was canceled. Extract the profile again.</translation>
        </message>
        <message>
            <source>请先在第 6 步提取价电子参考。</source>
            <translation>Extract the valence reference in step 6 first.</translation>
        </message>
        <message>
            <source>%1 · 参考回投</source>
            <translation>%1 · reference back-projection</translation>
        </message>
        <message>
            <source>第 5 步目标谱 · %1 条参考</source>
            <translation>Target spectrum from step 5 · %1 references</translation>
        </message>
        <message>
            <source> · 已应用透过率表</source>
            <translation> · Transmission table applied</translation>
        </message>
        <message>
            <source>平均 q %1 Å⁻¹ · 自由反冲估值 %2 eV</source>
            <translation>Mean q %1 Å⁻¹ · Estimated free-electron recoil %2 eV</translation>
        </message>
        <message>
            <source>该晶体参与了参考构建，回投只用于自洽检查。</source>
            <translation>This crystal contributed to the reference. Use its back-projection only to check consistency.</translation>
        </message>
        <message>
            <source>边前 Pearson VII</source>
            <translation>Pre-edge Pearson VII</translation>
        </message>
        <message>
            <source>扣后覆盖 %1 / %2 点 · %3 至 %4 eV</source>
            <translation>Coverage after subtraction · %1 of %2 points · %3 to %4 eV</translation>
        </message>
        <message>
            <source>参考洁净区</source>
            <translation>Clean reference ranges</translation>
        </message>
        <message>
            <source>提取高 q 价电子参考</source>
            <translation>Extract a high-q valence reference</translation>
        </message>
        <message>
            <source>参考晶体与能窗</source>
            <translation>Reference crystals and energy ranges</translation>
        </message>
        <message>
            <source>空白时按 q 初选</source>
            <translation>Leave blank to select by q</translation>
        </message>
        <message>
            <source>初选 q 下限</source>
            <translation>Minimum q for selection</translation>
        </message>
        <message>
            <source>参考晶体</source>
            <translation>Reference crystals</translation>
        </message>
        <message>
            <source>手选名单优先。只合并同一样品、动量方向可比的参考谱。组分与 HF 表在第 1 步设置。</source>
            <translation>Manual selection overrides the q threshold. Combine only references from the same sample with comparable momentum transfer directions. Set the composition and HF table in step 1.</translation>
        </message>
        <message>
            <source>一个连续区间</source>
            <translation>One continuous range</translation>
        </message>
        <message>
            <source>无目标结构的尾部</source>
            <translation>Tail free of target features</translation>
        </message>
        <message>
            <source>峰两侧，避开吸收边</source>
            <translation>Both flanks, excluding edges</translation>
        </message>
        <message>
            <source>HF 归一化 / eV</source>
            <translation>HF normalization / eV</translation>
        </message>
        <message>
            <source>芯谱尾部 / eV</source>
            <translation>Core tail / eV</translation>
        </message>
        <message>
            <source>参考洁净区 / eV</source>
            <translation>Clean reference ranges / eV</translation>
        </message>
        <message>
            <source>能窗写作 起点:终点，多段用逗号分隔。请核对宽谱与近边谱的曝光、通量标度和几何。</source>
            <translation>Enter start:end pairs separated by commas. Check exposure, flux scaling and geometry for the wide-range and near-edge spectra.</translation>
        </message>
        <message>
            <source>HF 总芯谱比例</source>
            <translation>Total HF core scale</translation>
        </message>
        <message>
            <source>壳层分界 / eV</source>
            <translation>Valence cutoff / eV</translation>
        </message>
        <message>
            <source>高斯 σ / a.u.</source>
            <translation>Gaussian σ / a.u.</translation>
        </message>
        <message>
            <source>奇函数上升 / a.u.</source>
            <translation>Odd term rise / a.u.</translation>
        </message>
        <message>
            <source>奇函数衰减 / a.u.</source>
            <translation>Odd term decay / a.u.</translation>
        </message>
        <message>
            <source>只拟合奇函数振幅。HF 总芯谱比例与芯电子不对称修正系数不同。</source>
            <translation>Only the amplitude of the odd term is fitted. The total HF core scale is separate from the core asymmetry factor.</translation>
        </message>
        <message>
            <source>HF 与动量轮廓参数</source>
            <translation>HF and momentum profile settings</translation>
        </message>
        <message>
            <source>可选透过率表 · TSV</source>
            <translation>Optional transmission table · TSV</translation>
        </message>
        <message>
            <source>首列 loss_eV，后接 all 或逐晶体列。宽谱和目标谱都除以透过率，留空不做吸收校正。</source>
            <translation>Use loss_eV as the first column, followed by all or one column per crystal. Both wide-range and target intensities are divided by transmission. Leave blank to skip absorption correction.</translation>
        </message>
        <message>
            <source>提取价电子参考</source>
            <translation>Extract valence reference</translation>
        </message>
        <message>
            <source>选择逐点透过率表</source>
            <translation>Select a transmission table by energy</translation>
        </message>
        <message>
            <source>请先载入宽谱。</source>
            <translation>Load a wide-range scan first.</translation>
        </message>
        <message>
            <source>按几何选择参考晶体</source>
            <translation>Select reference crystals by geometry</translation>
        </message>
        <message>
            <source>%1   q %2 Å⁻¹   %3°   %4–%5 eV</source>
            <translation>%1   q %2 Å⁻¹   %3°   %4–%5 eV</translation>
        </message>
        <message>
            <source>角度为散射角。样品取向需另行核对。清空文本框可恢复按 q 初选。</source>
            <translation>Angles refer to scattering angles. Verify sample orientation separately. Clear the field to restore selection by q.</translation>
        </message>
        <message>
            <source>未选择参考晶体，原名单已保留。</source>
            <translation>No reference crystals selected. The previous list has been retained.</translation>
        </message>
        <message>
            <source>没有达到初选 q 下限的晶体。请核对宽谱和参考名单。</source>
            <translation>No crystal meets the minimum q. Check the wide-range data and reference list.</translation>
        </message>
        <message>
            <source>请在第 1 步填写元素与化学比。</source>
            <translation>Enter the elements and stoichiometric ratios in step 1.</translation>
        </message>
        <message>
            <source>HF 归一化区间</source>
            <translation>HF normalization range</translation>
        </message>
        <message>
            <source>芯谱尾部区间</source>
            <translation>Core tail ranges</translation>
        </message>
        <message>
            <source>正在提取高 q 价电子参考…</source>
            <translation>Extracting the high-q valence reference…</translation>
        </message>
        <message>
            <source>目标谱与宽谱强度单位不同，请核对 I₀ 归一化。</source>
            <translation>The target and wide-range spectra have different intensity units. Check I₀ normalization.</translation>
        </message>
        <message>
            <source>已从 %1 条宽谱构建参考。请检查动量覆盖后进入第 7 步。</source>
            <translation>Reference built from %1 wide-range spectra. Check momentum coverage before proceeding to step 7.</translation>
        </message>
        <message>
            <source>%1 条参考 · pz %2 至 %3 a.u. · %4 对网格点 · Pearson 补全 %5 点</source>
            <translation>%1 references · pz %2 to %3 a.u. · %4 grid pairs · %5 points filled by Pearson fit</translation>
        </message>
        <message>
            <source>实测扣芯</source>
            <translation>Measured minus core</translation>
        </message>
        <message>
            <source>平滑偶分量</source>
            <translation>Smoothed even part</translation>
        </message>
        <message>
            <source>拟合奇分量</source>
            <translation>Fitted odd part</translation>
        </message>
        <message>
            <source>转移参考</source>
            <translation>Transfer profile</translation>
        </message>
        <message>
            <source>价电子康普顿轮廓</source>
            <translation>Valence Compton profile</translation>
        </message>
        <message>
            <source>窄谱 / 分项拟合</source>
            <translation>Narrow scan / component fits</translation>
        </message>
        <message>
            <source>低 q · 边前 Pearson VII</source>
            <translation>Low q · pre-edge Pearson VII</translation>
        </message>
        <message>
            <source>跨 q · 价电子参考转移</source>
            <translation>Cross-q valence transfer</translation>
        </message>
        <message>
            <source>按 q 分流 · Pearson / 转移</source>
            <translation>By q · Pearson or transfer</translation>
        </message>
        <message>
            <source>提取方法</source>
            <translation>Extraction method</translation>
        </message>
        <message>
            <source>逐晶体芯激发提取</source>
            <translation>Core excitations by crystal</translation>
        </message>
        <message>
            <source>请指定分界</source>
            <translation>Set a threshold</translation>
        </message>
        <message>
            <source>仅填写边前区</source>
            <translation>Pre-edge ranges only</translation>
        </message>
        <message>
            <source>留空不扣残余直线</source>
            <translation>Leave blank to skip</translation>
        </message>
        <message>
            <source>分流 q</source>
            <translation>q threshold</translation>
        </message>
        <message>
            <source>Pearson / eV</source>
            <translation>Pearson / eV</translation>
        </message>
        <message>
            <source>残余直线 / eV</source>
            <translation>Residual line / eV</translation>
        </message>
        <message>
            <source>预览当前晶体</source>
            <translation>Preview selected crystal</translation>
        </message>
        <message>
            <source>可选第二组窗口</source>
            <translation>Optional alternate ranges</translation>
        </message>
        <message>
            <source>比较一次与二次外推</source>
            <translation>Compare linear and quadratic extrapolation</translation>
        </message>
        <message>
            <source>对照窗 / eV</source>
            <translation>Alternate ranges / eV</translation>
        </message>
        <message>
            <source>比较只更新预览，不改变批量参数。</source>
            <translation>Comparison updates only the preview. Batch settings remain unchanged.</translation>
        </message>
        <message>
            <source>窄谱背景敏感性</source>
            <translation>Narrow-scan background sensitivity</translation>
        </message>
        <message>
            <source>将从最终谱扣除 %1。要保留完整目标边，请勿选择目标壳层。</source>
            <translation>The final spectrum will exclude %1. Leave the target shell unchecked to retain the entire edge.</translation>
        </message>
        <message>
            <source>所选壳层</source>
            <translation>the selected shells</translation>
        </message>
        <message>
            <source>请在第 1 步开启「测量 Compton」，再到第 6 步提取高 q 价电子参考。</source>
            <translation>Enable Compton measurements in step 1 and extract a high-q valence reference in step 6.</translation>
        </message>
        <message>
            <source>平均 q 低于分界时拟合边前尾部，其余转移参考。请按样品与重叠程度设定分界。</source>
            <translation>Fit the pre-edge tail below the mean q threshold and transfer the reference at or above it. Set the threshold for this sample and the degree of overlap.</translation>
        </message>
        <message>
            <source>只用边前数据约束零常数项 Pearson VII。短能窗请比较局部背景。</source>
            <translation>Fit a zero-offset Pearson VII to pre-edge data only. For narrow windows, compare local background fits.</translation>
        </message>
        <message>
            <source>按目标几何转移价电子背景，保留目标芯谱。参考覆盖外记为缺失。</source>
            <translation>Transfer the valence background using the target geometry and retain the target core signal. Points outside the reference range are marked as missing.</translation>
        </message>
        <message>
            <source>残余直线</source>
            <translation>Residual line</translation>
        </message>
        <message>
            <source>价电子背景</source>
            <translation>Valence background</translation>
        </message>
        <message>
            <source>转移价电子背景</source>
            <translation>Transferred valence background</translation>
        </message>
        <message>
            <source>请按当前样品的边与背景重叠情况指定分流 q。</source>
            <translation>Set the q threshold based on how much the edge overlaps the background in this sample.</translation>
        </message>
        <message>
            <source>残余直线能区</source>
            <translation>Residual line fit ranges</translation>
        </message>
        <message>
            <source>Pearson 边前能区</source>
            <translation>Pearson pre-edge ranges</translation>
        </message>
        <message>
            <source>请填写 Pearson 边前能区。</source>
            <translation>Enter the pre-edge ranges for the Pearson fit.</translation>
        </message>
        <message>
            <source>正在预览芯激发提取…</source>
            <translation>Previewing core excitation extraction…</translation>
        </message>
        <message>
            <source>正在逐晶体提取芯激发…</source>
            <translation>Extracting core excitations for each crystal…</translation>
        </message>
        <message>
            <source>缺少分流所需的晶体平均 q。</source>
            <translation>Selecting a method by q requires the mean q of each crystal.</translation>
        </message>
        <message>
            <source>已预览 %1。</source>
            <translation>Preview ready for %1.</translation>
        </message>
        <message>
            <source>成功 %1 条 · 其中部分覆盖 %2 条 · 失败 %3 条</source>
            <translation>Processed %1 · Partial coverage for %2 of these · Failed %3</translation>
        </message>
        <message>
            <source> · %1：%2</source>
            <translation> · %1 — %2</translation>
        </message>
        <message>
            <source>对照窗</source>
            <translation>Alternate ranges</translation>
        </message>
        <message>
            <source>对照窗 · %1 阶</source>
            <translation>Alternate · order %1</translation>
        </message>
        <message>
            <source>原窗 · %1 阶</source>
            <translation>Original · order %1</translation>
        </message>
        <message>
            <source>%1 R² %2</source>
            <translation>%1 R² %2</translation>
        </message>
        <message>
            <source>仅比较背景外推，批量设置与已保存结果保持不变。</source>
            <translation>Comparing extrapolated backgrounds only. Batch settings and saved results remain unchanged.</translation>
        </message>
        <message>
            <source>宽谱与目标谱的透过率校正状态不同，请载入同一处理阶段的数据。</source>
            <translation>Transmission correction differs between the wide-range and target scans. Load data from the same processing stage.</translation>
        </message>
        <message>
            <source>将第 5 步叠加强度除以参与叠加的扫描数，用于近边预览、拼接或参考转移。</source>
            <translation>Divide the summed intensity from step 5 by the number of contributing scans for near-edge preview, splicing or reference transfer.</translation>
        </message>
        <message>
            <source>宽谱样品「%1」与目标「%2」名称不同，请核实样品和取向。</source>
            <translation>The wide-range sample “%1” and target “%2” have different names. Check the sample and orientation.</translation>
        </message>
        <message>
            <source>上图显示透过率校正前的输入。下图参考和第 7 步目标已校正。</source>
            <translation>The upper plot shows the input before transmission correction. The reference below and the step 7 target have been corrected.</translation>
        </message>
        <message>
            <source> · 宽谱 HF 比例 %1</source>
            <translation> · Wide-range HF scale %1</translation>
        </message>
        <message>
            <source>全能区</source>
            <translation>Full range</translation>
        </message>
        <message>
            <source>将预览与导出范围恢复到当前结果的完整能区。</source>
            <translation>Reset both preview and export to the entire energy range of this result.</translation>
        </message>
        <message>
            <source> · 已去除空气散射本底</source>
            <translation> · Air-scattering background subtracted</translation>
        </message>
        <message>
            <source> · 已应用逐晶体谱本底扣除</source>
            <translation> · Per-crystal spectrum background subtracted</translation>
        </message>
        <message>
            <source> 警告 · %1</source>
            <translation> Warning · %1</translation>
        </message>
    </context>
    <context>
        <name>SpectralMaskDialog</name>
        <message>
            <source>放弃预览</source>
            <translation>Discard preview</translation>
        </message>
        <message><source>全部晶体确认后，一次性应用谱分解掩膜。</source><translation>Review all crystals to apply the spectral masks together.</translation></message>
        <message><source>晶体</source><translation>Crystal</translation></message>
        <message><source>采用所选组分</source><translation>Use selected component</translation></message>
        <message><source>分解全部晶体</source><translation>Decompose all crystals</translation></message>
        <message><source>批量采用所选组分</source><translation>Use selected component in batch</translation></message>
        <message><source>对待确认晶体使用相同的组分编号、阈值和符号。组分编号对应各晶体自己的分解结果。</source><translation>Use the same component number, threshold and sign for unreviewed crystals. Component numbers refer to each crystal's own decomposition.</translation></message>
        <message><source>不采用，保留原 ROI</source><translation>Keep original ROI</translation></message>
        <message><source>计算失败</source><translation>Calculation failed</translation></message>
        <message><source>待确认</source><translation>Awaiting review</translation></message>
        <message><source>未计算</source><translation>Not calculated</translation></message>
        <message><source>保留原 ROI</source><translation>Keep original ROI</translation></message>
        <message><source>采用组分 %1</source><translation>Use component %1</translation></message>
        <message><source>已确认 %1 / %2</source><translation>Reviewed %1 / %2</translation></message>
        <message><source>应用谱分解掩膜</source><translation>Apply spectral masks</translation></message>
        <message><source>当前原始 ROI</source><translation>Current original ROI</translation></message>
        <message><source>组分 %1 · 已采用 %2 个 · 无可用组分，保留原 ROI %3 个 · 待确认 %4 个</source><translation>Component %1 · Applied to %2 · %3 kept their original ROI (no usable component) · %4 awaiting review</translation></message>
        <message><source>分解完成 · 成功 %1 个 · 无可用组分 %2 个 · 失败 %3 个</source><translation>Decomposition complete · %1 succeeded · %2 had no usable component · %3 failed</translation></message>
        <message><source>无法创建像素谱缓存。</source><translation>Could not create the pixel spectra cache.</translation></message>
        <message><source>无法写入像素谱缓存。</source><translation>Could not write the pixel spectra cache.</translation></message>
        <message><source>无法读取像素谱缓存，请重新分解当前晶体。</source><translation>Could not read the pixel spectra cache. Decompose the current crystal again.</translation></message>
        <message><source>%1 原始 ROI 已更新，共 %2 个像素。</source><translation>Original ROI for %1 updated to %2 pixels.</translation></message>
        <message>
            <source>上一个晶体</source>
            <translation>Previous crystal</translation>
        </message>
        <message>
            <source>下一个晶体</source>
            <translation>Next crystal</translation>
        </message>
        <message>
            <source>关闭</source>
            <translation>Close</translation>
        </message>
        <message>
            <source>应用并下一个</source>
            <translation>Apply and next</translation>
        </message>
        <message>
            <source>%1 已应用掩膜，保留 %2 个像素。</source>
            <translation>Mask applied to %1 with %2 retained pixels.</translation>
        </message>
        <message>
            <source>掩膜与谱分辨 · %1</source>
            <translation>Masks and Spectral Discrimination · %1</translation>
        </message>
        <message>
            <source>参考 XRS 扫描</source>
            <translation>Reference XRS scan</translation>
        </message>
        <message>
            <source>浏览…</source>
            <translation>Browse…</translation>
        </message>
        <message>
            <source>分解方法</source>
            <translation>Method</translation>
        </message>
        <message>
            <source>组分数</source>
            <translation>Components</translation>
        </message>
        <message>
            <source>从初始 ROI 分解</source>
            <translation>Decompose initial ROI</translation>
        </message>
        <message>
            <source>用保留像素再分解</source>
            <translation>Refine retained pixels</translation>
        </message>
        <message>
            <source>目标组分</source>
            <translation>Sample component</translation>
        </message>
        <message>
            <source>反转组分符号</source>
            <translation>Reverse component sign</translation>
        </message>
        <message>
            <source>协方差阈值 / 正峰值</source>
            <translation>Covariance / positive maximum</translation>
        </message>
        <message>
            <source>协方差绝对阈值</source>
            <translation>Absolute covariance cutoff</translation>
        </message>
        <message>
            <source>候选与保留像素</source>
            <translation>Candidate and retained pixels</translation>
        </message>
        <message>
            <source>逐像素协方差</source>
            <translation>Covariance by pixel</translation>
        </message>
        <message>
            <source>积分谱对照</source>
            <translation>Integrated spectra</translation>
        </message>
        <message>
            <source>应用到此晶体</source>
            <translation>Apply to crystal</translation>
        </message>
        <message>
            <source>正在读取像素谱并分解…</source>
            <translation>Reading and decomposing pixel spectra…</translation>
        </message>
        <message>
            <source>取消</source>
            <translation>Cancel</translation>
        </message>
        <message>
            <source>已取消。</source>
            <translation>Cancelled.</translation>
        </message>
        <message>
            <source>组分谱 · 所选组分为实线</source>
            <translation>Component spectra · selected component shown solid</translation>
        </message>
        <message>
            <source>入射能量 (keV)</source>
            <translation>Incident energy (keV)</translation>
        </message>
        <message>
            <source>单位范数组分</source>
            <translation>Unit-norm component</translation>
        </message>
        <message>
            <source>候选 = 1，保留 = 2</source>
            <translation>Candidate = 1, retained = 2</translation>
        </message>
        <message>
            <source>协方差</source>
            <translation>Covariance</translation>
        </message>
        <message>
            <source>阈值</source>
            <translation>Cutoff</translation>
        </message>
        <message>
            <source>初始 ROI 像素序号</source>
            <translation>Pixel index in initial ROI</translation>
        </message>
        <message>
            <source>本轮候选</source>
            <translation>Current candidates</translation>
        </message>
        <message>
            <source>保留像素</source>
            <translation>Retained pixels</translation>
        </message>
        <message>
            <source>第 %1 轮 · 保留 %2 / %3 像素 · 协方差阈值 %4 · 相对重构残差 %5</source>
            <translation>Round %1 · %2 of %3 pixels retained · covariance cutoff %4 · relative residual %5</translation>
        </message>
        <message>
            <source> · 达到迭代上限</source>
            <translation> · iteration limit reached</translation>
        </message>
    </context>
    <context>
        <name>SpectralMask</name>
        <message>
            <source>已取消。</source>
            <translation>Cancelled</translation>
        </message>
        <message>
            <source>组分数须在有效像素数和能量点数允许的范围内。</source>
            <translation>Component count exceeds the available pixels or energy points.</translation>
        </message>
        <message>
            <source>像素谱矩阵维度不一致。</source>
            <translation>Invalid pixel spectra dimensions.</translation>
        </message>
        <message>
            <source>谱数据须为有限值，NNMF 还要求强度非负。</source>
            <translation>NNMF requires non-negative intensities. All methods require finite data.</translation>
        </message>
        <message>
            <source>候选像素在参考扫描中没有信号。</source>
            <translation>The selected pixels contain no signal.</translation>
        </message>
        <message>
            <source>中心化后可分辨的组分不足，请减少组分数。</source>
            <translation>Too few independent spectra after centering. Reduce the component count.</translation>
        </message>
        <message>
            <source>ICA 分离方向退化，请减少组分数或选择 PCA。</source>
            <translation>ICA direction is degenerate. Reduce components or use PCA.</translation>
        </message>
    </context>
    <context>
        <name>WorkspacePaths</name>
        <message>
            <source>无法创建工作区目录 %1。</source>
            <translation>Could not create workspace directory %1.</translation>
        </message>
        <message>
            <source>请选择一个可用的工作文件夹。</source>
            <translation>Select an accessible workspace folder.</translation>
        </message>
        <message>
            <source>无法保存工作区设置。</source>
            <translation>Could not save workspace settings.</translation>
        </message>
        <message>
            <source>工作文件夹不可用，请重新指定工作区。</source>
            <translation>The workspace folder is unavailable. Set the workspace again.</translation>
        </message>
    </context>
    <context>
        <name>WorkflowUi</name>
        <message><source>剔除首帧</source><translation>Skip first frame</translation></message>
        <message><source>默认开启，逐个晶体判断是否剔除首帧。第 3 步控制弹性拟合，第 4、5 步控制样品谱。调整样品谱开关后重新计算 Q 并叠加。</source><translation>Enabled by default. Each crystal is checked separately. Step 3 controls the elastic fit. Steps 4 and 5 control sample spectra. Recalculate Q and sum after changing the sample setting.</translation></message>
        <message>
            <source>逐帧 · 机器学习</source>
            <translation>Per frame · Machine learning</translation>
        </message>
        <message>
            <source>从光斑外学习条纹。可选择相同几何的移动样品训练扫描。检查拟合区域和疑似截顶提示，未测空白时请谨慎解释净强度。</source>
            <translation>Learn streaks from pixels outside the spots. Optionally select a moving-sample training scan with matching geometry. Check the fit mask and clipping flags. Interpret net intensities with care if no blank was measured.</translation>
        </message>
        <message>
            <source>谱预测</source>
            <translation>Spectrum Prediction</translation>
        </message>
        <message>
            <source>用当前配比与几何计算 DABAX 截面谱。勾选计算计数率可填写实验条件。</source>
            <translation>Calculate the DABAX cross section. Select Calculate count rate to enter experimental settings.</translation>
        </message>
        <message>
            <source>导入两列截面表，核对能量轴和截面单位。</source>
            <translation>Import two columns and check the energy axis and cross-section units.</translation>
        </message>
        <message>
            <source>选择曲线</source>
            <translation>Choose a curve</translation>
        </message>
        <message>
            <source>截面叠图默认输出总截面。点图例可改选芯电子或价电子，也可切换到计数率或指定壳层。</source>
            <translation>The overlay sends the total by default. Click a legend entry for core or valence, or choose count rate or a shell.</translation>
        </message>
        <message>
            <source>加入数据比较</source>
            <translation>Add to Comparison</translation>
        </message>
        <message>
            <source>将所选谱线的完整数据加入当前比较，保留已有谱线。没有能区交集时会新建能区。</source>
            <translation>Append the full selected curve to the current comparison. Disjoint ranges open in a new energy region.</translation>
        </message>
        <message>
            <source>预测参数、导入的截面表和已加入比较的谱线随项目保存。</source>
            <translation>Save parameters, imported cross sections and comparison curves with the project.</translation>
        </message>
        <message>
            <source>谱图图例</source>
            <translation>Spectrum legend</translation>
        </message>
        <message>
            <source>悬停高亮，单击单独查看一条谱线，再次单击或按 Esc 恢复。</source>
            <translation>Hover to highlight. Click to isolate a curve. Click again or press Esc to restore.</translation>
        </message>
        <message>
            <source>扣后谱</source>
            <translation>After subtraction</translation>
        </message>
        <message>
            <source>上下图共用横轴，各自缩放纵轴。点「叠加显示」可用同一纵轴比较。</source>
            <translation>The panels share X with independent Y scales. Choose Overlay to compare on one Y scale.</translation>
        </message>
        <message>
            <source>右键谱图</source>
            <translation>Right-click a spectrum</translation>
        </message>
        <message>
            <source>按当前能区适配纵轴、调整采样标记、复制高清谱图或导出 PNG 和 PDF。</source>
            <translation>Fit Y to the visible X range, adjust markers, copy a high-resolution figure or export PNG and PDF.</translation>
        </message>
        <message>
            <source>从 ROI 或复核页返回当前步骤。在谱学主页返回数据浏览。</source>
            <translation>Return from ROI or a review to the current step. From spectroscopy, return to the data browser.</translation>
        </message>
        <message>
            <source>ROI 与分析</source>
            <translation>ROI and analysis</translation>
        </message>
        <message>
            <source>切换页面</source>
            <translation>Switch pages</translation>
        </message>
        <message>
            <source>使用顶部切换栏直接进入另一个模块。再次打开时保留当前步骤。</source>
            <translation>Switch modules from the top bar. Return to resume the current step.</translation>
        </message>
        <message>
            <source>从分析进入 ROI 或复核页时，返回原步骤。其他页面返回数据浏览。</source>
            <translation>From an ROI or review page opened in an analysis, return to that step. From other pages, go back to the data browser.</translation>
        </message>
        <message>
            <source>手动 ROI</source>
            <translation>Manual ROI</translation>
        </message>
        <message>
            <source>谱学使用弹性扫描，成像和 IXS 使用样品文件。单击已有框选择晶体，拖动绘制选区。</source>
            <translation>Spectroscopy uses the elastic scan. Imaging and IXS use the sample scan. Click an existing box to select a crystal or drag to draw an ROI.</translation>
        </message>
        <message>
            <source>自动 ROI</source>
            <translation>Detect ROIs</translation>
        </message>
        <message>
            <source>成像与 IXS</source>
            <translation>Imaging and IXS</translation>
        </message>
        <message>
            <source>校验输入后查看标定、剖面或三维结果。点击右上方返回按钮退出报告或参数页。</source>
            <translation>After checking inputs, inspect calibration, sections or 3D results. Use the top right button to return from a report or settings.</translation>
        </message>
        <message>
            <source>新建项目 / 打开项目。可在同一个项目中添加多个样品。</source>
            <translation>Create or open a project. A single project can contain multiple samples.</translation>
        </message>
        <message>
            <source>保存整个项目，包括工作区、全部样品、测量、分析结果、比较与日志。</source>
            <translation>Save the entire project, including the workspace, all samples, measurements, analysis results, comparisons and log.</translation>
        </message>
        <message>
            <source>项目概览。双击测量或分析模块恢复工作，切到日志页查看处理记录。</source>
            <translation>Open the project overview. Double-click a measurement or module to resume work, or view processing history in the log tab.</translation>
        </message>
        <message>
            <source>勾选项目中的原始谱、扣背景谱或目录中的谱文件。计算谱和实验谱可放在同一能区。</source>
            <translation>Select original or background-subtracted project spectra and files from a directory. Compare calculated and measured curves in one energy range.</translation>
        </message>
        <message>
            <source>将比较随项目保存。导入旧版比较文件时保留原文件。</source>
            <translation>Save comparisons with the project. Importing legacy comparisons leaves the originals intact.</translation>
        </message>
        <message>
            <source>平滑与对齐</source>
            <translation>Smoothing and alignment</translation>
        </message>
        <message>
            <source>选中谱线后设置 SG 平滑或能量平移。原始点可叠加查看，原始值随数据一起导出。</source>
            <translation>Select a curve to set SG smoothing or shift its energy. Overlay the original points and export the original values with the processed data.</translation>
        </message>
        <message>
            <source>新建样品。右上角的样品列表可以切换样品。</source>
            <translation>Create a sample. Use the sample list at the top right to switch samples.</translation>
        </message>
        <message>
            <source>保存当前样品。工作区会分别保存每个样品，并更新比较和索引。</source>
            <translation>Save the current sample. A workspace saves each sample separately and updates the comparison and index.</translation>
        </message>
        <message>
            <source>另存当前样品</source>
            <translation>Save current sample as</translation>
        </message>
        <message>
            <source>另存一份可独立打开的样品文件。跨样品比较保留在工作区。</source>
            <translation>Save an independent sample file. Cross-sample comparisons stay in the workspace.</translation>
        </message>
        <message>
            <source>添加扫描</source>
            <translation>Add scans</translation>
        </message>
        <message>
            <source>先选样品，再添加测量并选择类型和吸收边。直接添加扫描会自动建立第一项测量。</source>
            <translation>Select a sample, then add a measurement and choose the type and edge. Adding scans directly creates the first measurement.</translation>
        </message>
        <message>
            <source>保存并比较</source>
            <translation>Save and compare</translation>
        </message>
        <message>
            <source>在第 5 步保存总谱，然后选择要比较的数据列。</source>
            <translation>Save the total spectrum in step 5 and choose which columns to compare.</translation>
        </message>
        <message>
            <source>从一个或多个样品选择已保存的谱线，也可以拖入谱文件、目录或旧版 .compare.json 文件。</source>
            <translation>Select saved spectra from one or more samples, or drop files, folders or legacy .compare.json files here.</translation>
        </message>
        <message>
            <source>从文件添加谱线</source>
            <translation>Add spectra from files</translation>
        </message>
        <message>
            <source>比较随样品或工作区保存。导入旧版比较文件时保留原文件。</source>
            <translation>Comparisons are saved with the sample or workspace. Imported legacy files remain unchanged.</translation>
        </message>
        <message>
            <source>添加谱线，在导入清单中核对通道和能区。</source>
            <translation>Add spectra and check the channels and energy ranges before import.</translation>
        </message>
        <message>
            <source>撤销 / 重做数据比较中的编辑</source>
            <translation>Undo / redo comparison edits</translation>
        </message>
        <message>
            <source>返回数据浏览器，保留当前比较。</source>
            <translation>Return to the data browser and keep this comparison.</translation>
        </message>
        <message><source>数据比较</source><translation>Data Comparison</translation></message>
        <message><source>工具 → 数据比较</source><translation>Tools → Data Comparison</translation></message>
        <message><source>可直接拖入谱文件、结果目录或 .compare.json 项目。</source><translation>Drop spectra, results folders or a .compare.json project here.</translation></message>
        <message><source>新建 / 打开比较项目</source><translation>New / Open comparison project</translation></message>
        <message><source>另存比较项目 / 打开项目设置</source><translation>Save comparison project as / Project settings</translation></message>
        <message><source>从文件或文件夹添加谱线，在导入清单中核对通道和目标组。</source><translation>Add spectra from files or folders. Review channels and target groups before importing.</translation></message>
        <message><source>叠加 / 瀑布 / 比值 / 差谱 / 概览</source><translation>Overlay / Waterfall / Ratio / Difference / Overview</translation></message>
        <message><source>自动量程 / 对数纵轴 / 网格</source><translation>Auto range / Log Y / Grid</translation></message>
        <message><source>撤销 / 重做比较项目中的编辑</source><translation>Undo / Redo comparison edits</translation></message>
        <message><source>返回数据浏览器，保留比较项目。</source><translation>Return to the browser and keep the comparison open.</translation></message>
        <message><source>收起参数面板</source><translation>Collapse parameters</translation></message>
        <message><source>展开参数面板</source><translation>Expand parameters</translation></message>
        <message>
            <source>载入方案</source>
            <translation>Load</translation>
        </message>
        <message>
            <source>保存方案</source>
            <translation>Save</translation>
        </message>
        <message>
            <source>打开结果</source>
            <translation>Results</translation>
        </message>
        <message>
            <source>操作与快捷键</source>
            <translation>Controls and shortcuts</translation>
        </message>
        <message>
            <source>数据浏览</source>
            <translation>Data browser</translation>
        </message>
        <message>
            <source>从磁盘导入或批量导入。导入列表随当前项目保存。切换样品时列表保持不变，每项测量单独选择扫描。</source>
            <translation>Import files individually or in batches. The file list is saved with this project and stays the same when you switch samples. Select scans separately for each measurement.</translation>
        </message>
        <message>
            <source>保存工作区</source>
            <translation>Save workspace</translation>
        </message>
        <message>
            <source>打开谱学工作区</source>
            <translation>Open spectroscopy</translation>
        </message>
        <message>
            <source>右键文件树</source>
            <translation>Right-click file tree</translation>
        </message>
        <message>
            <source>在谱学列表中定位扫描，或复制文件和节点路径。</source>
            <translation>Locate a scan in spectroscopy or copy file and node paths.</translation>
        </message>
        <message>
            <source>筛选已加载节点 / 输入数据集路径</source>
            <translation>Filter loaded nodes / enter a dataset path</translation>
        </message>
        <message>
            <source>图形 / 表格 / 详情</source>
            <translation>Plot / Table / Details</translation>
        </message>
        <message>
            <source>Ctrl 单击图形</source>
            <translation>Ctrl+click the plot</translation>
        </message>
        <message>
            <source>定位表中数值，双击单元格返回图形并标记该点。</source>
            <translation>Find a value in the table. Double-click a cell to mark it on the plot.</translation>
        </message>
        <message>
            <source>上一个 / 下一个文件。勾选“同一通道”可保持路径和帧。</source>
            <translation>Previous / next file. Check Link channel to keep the path and frame.</translation>
        </message>
        <message>
            <source>上一帧 / 下一帧。勾选“固定色标”可按同一范围比较。</source>
            <translation>Previous / next frame. Use Lock scale to compare with the same color range.</translation>
        </message>
        <message>
            <source>复制表格选区 / 附带表头复制。采样预览只复制显示的点。</source>
            <translation>Copy selected cells / include headers. Sampled previews only copy displayed points.</translation>
        </message>
        <message>
            <source>显示或隐藏文件树</source>
            <translation>Show or hide the file tree</translation>
        </message>
        <message>
            <source>谱学与绘图</source>
            <translation>Spectroscopy and plots</translation>
        </message>
        <message>
            <source>切换到可用的谱学步骤。</source>
            <translation>Go to an available spectroscopy step.</translation>
        </message>
        <message>
            <source>进入下一步。编辑数值时单按 Enter 只确认输入。</source>
            <translation>Go to the next step. Enter alone confirms a value when editing.</translation>
        </message>
        <message>
            <source>扫描列表</source>
            <translation>Scan list</translation>
        </message>
        <message>
            <source>选中行用于管理扫描，勾选框决定哪些扫描参与计算。</source>
            <translation>Select rows to manage scans. Only checked scans are processed.</translation>
        </message>
        <message>
            <source>晶体表</source>
            <translation>Crystals</translation>
        </message>
        <message>
            <source>第 5 步选「总谱」可单看求和曲线。用 Ctrl 或 Shift 多选晶体后点击叠看，纳入或排除晶体才会改变求和。</source>
            <translation>In step 5, choose Total spectrum to see the sum alone. Select rows with Ctrl or Shift to overlay crystals. Use Include or Exclude to change the sum.</translation>
        </message>
        <message>
            <source>左键拖动 / 滚轮</source>
            <translation>Drag / scroll</translation>
        </message>
        <message>
            <source>框选放大 / 以指针为中心缩放。ROI 编辑区左键用于画框。</source>
            <translation>Zoom in on a rectangle / zoom around the cursor. Dragging in the ROI editor draws a region.</translation>
        </message>
        <message>
            <source>Shift 拖动 / 中键拖动</source>
            <translation>Shift+drag / middle drag</translation>
        </message>
        <message>
            <source>在浏览图和谱线上平移。双击复位。</source>
            <translation>Pan browser and spectrum plots. Double-click to reset.</translation>
        </message>
        <message>
            <source>固定横轴</source>
            <translation>Lock X</translation>
        </message>
        <message>
            <source>切换同单位的谱线时保留当前横轴范围。</source>
            <translation>Keep the visible X range across spectra with the same units.</translation>
        </message>
        <message>
            <source>能窗输入框内的准星</source>
            <translation>Energy field crosshair</translation>
        </message>
        <message>
            <source>点击准星，再在能量图上拖动。按住 Ctrl 追加一段，Ctrl+Z 撤销。</source>
            <translation>Click the crosshair and drag across the energy plot. Hold Ctrl to append, Ctrl+Z to undo.</translation>
        </message>
        <message>
            <source>取消正在进行的框选或平移。</source>
            <translation>Cancel an active selection or pan.</translation>
        </message>
        <message>
            <source>关闭</source>
            <translation>Close</translation>
        </message>
        <message>
            <source>复制选区</source>
            <translation>Copy selection</translation>
        </message>
        <message>
            <source>复制选区及表头</source>
            <translation>Copy selection with headers</translation>
        </message>
        <message>
            <source>保存整个项目，包括自动 ROI 候选光斑和匹配草稿。谱分解掩膜需先应用。</source>
            <translation>Save the entire project, including detected spots and draft assignments. Apply spectral masks before saving.</translation>
        </message>
        <message>
            <source>参考位置</source>
            <translation>Reference positions</translation>
        </message>
        <message>
            <source>寻找临近光斑默认搜索全部晶体。可在预览中改为仅所选晶体。应用勾选后，用 Shift 单击修正中心。</source>
            <translation>Find Nearby Spots searches all crystals by default. Choose Selected crystals only in the preview to narrow the search. After applying, Shift-click to adjust a centre.</translation>
        </message>
        <message>
            <source>在手动 ROI 表格中多选或连选，按 Delete 清除所选，按 Ctrl+Z 撤销编辑。</source>
            <translation>In the manual ROI table, select multiple rows or a range. Press Delete to clear them or Ctrl+Z to undo an edit.</translation>
        </message>
        <message>
            <source>识别后可用参考粗配对预览候选掩膜。核对 60 和 15 个晶体，明确标记失效项，全部确认后保存通用 ROI。</source>
            <translation>After detection, use Match by Reference to preview masks. Check the 60 and 15 crystals, mark exclusions, then save the shared ROI.</translation>
        </message>
        <message>
            <source>点“帧求和”累加所有帧，或指定首帧和末帧。点“单帧”返回原帧。</source>
            <translation>Choose Sum frames to add all frames or set the first and last frame. Choose Single to return to the previous frame.</translation>
        </message>
        <message>
            <source>去空气散射</source>
            <translation>Remove Air Scattering</translation>
        </message>
        <message>
            <source>当前测量</source>
            <translation>Measurement</translation>
        </message>
        <message>
            <source>在谱学中选择弹性参考、ROI 和扫描。这里沿用当前样品的测量和弹性标定。</source>
            <translation>Choose the reference, ROIs and scans in Spectroscopy. The tool uses the current measurement and calibration.</translation>
        </message>
        <message>
            <source>提取并扣除</source>
            <translation>Extract and subtract</translation>
        </message>
        <message>
            <source>选择暗区先验 + NMF 或实测空白。提取后按扫描和晶体对照扣前、本底和扣后谱。</source>
            <translation>Choose dark regions with NMF or a measured blank. Compare input, background and corrected spectra by scan and crystal.</translation>
        </message>
        <message>
            <source>查看参照区</source>
            <translation>View references</translation>
        </message>
        <message>
            <source>橙色为积分区，青色为暗区参照。点击「返回谱线」继续查看同一晶体。</source>
            <translation>Orange marks the integration area and cyan marks dark references. Return to spectra to keep inspecting the same crystal.</translation>
        </message>
        <message>
            <source>前往叠加</source>
            <translation>Go to combination</translation>
        </message>
        <message>
            <source>检查扣除结果后回到谱学第 5 步计算 Q 并叠加。要还原未扣谱，请关闭扣除并重新提取。</source>
            <translation>After reviewing the result, calculate Q and combine in step 5 of Spectroscopy. To restore the original spectra, turn subtraction off and extract again.</translation>
        </message>
        <message>
            <source>直接打开扫描文件，选择 MINIPIX 或 LAMBDA。默认求和所有帧，也可指定首末帧。</source>
            <translation>Open scans and select MINIPIX or LAMBDA. Sum all frames by default or choose the first and last frames.</translation>
        </message>
        <message>
            <source>估计并扣除</source>
            <translation>Subtract</translation>
        </message>
        <message>
            <source>先保护光斑再拟合二维弥散本底。半径与保护宽度以像素为单位。仅凭图像不能判定本底全来自空气。</source>
            <translation>Protect spots before fitting a diffuse 2D background. Radius and guard are in pixels. Images alone cannot attribute all background to air.</translation>
        </message>
        <message>
            <source>三图对照</source>
            <translation>Comparison</translation>
        </message>
        <message>
            <source>滚轮同步缩放，拖动平移，双击复位。关闭增强预览可查看带正负号的未平滑净图。</source>
            <translation>Zoom all panels with the wheel, drag to pan and double-click to reset. Disable enhancement for unsmoothed signed net counts.</translation>
        </message>
        <message>
            <source>导出结果</source>
            <translation>Export</translation>
        </message>
        <message>
            <source>HDF5 内的 net_counts 等于原始求和减去估计本底。增强图只作预览。项目保存输入和参数，重开时重新计算。</source>
            <translation>HDF5 net_counts equals the raw sum minus the fitted background. Enhancement is for preview only. Projects store inputs and settings and recalculate on reopen.</translation>
        </message>
        <message>
            <source>多角度 q 合并</source>
            <translation>Multi-angle q Merge</translation>
        </message>
        <message>
            <source>添加同一样品、同一吸收边的逐晶体谱。也可拖入多个第 5 步结果目录。</source>
            <translation>Add per-crystal spectra from the same sample and edge. You can also drop multiple step 5 result folders.</translation>
        </message>
        <message>
            <source>分箱</source>
            <translation>Binning</translation>
        </message>
        <message>
            <source>按平均 q 或逐点 q(E) 分箱。单击柱形查看实测谱，星号表示只覆盖部分能区。</source>
            <translation>Group by mean q or pointwise q(E). Click a bar to inspect spectra. An asterisk marks partial energy coverage.</translation>
        </message>
        <message>
            <source>重叠区</source>
            <translation>Overlap</translation>
        </message>
        <message>
            <source>默认先在各状态内平均，再对状态等权合并。核对各状态的倍率和扫描次数。</source>
            <translation>By default, average within settings and then give settings equal weight. Check the scales and scan counts.</translation>
        </message>
        <message>
            <source>缺测区</source>
            <translation>Gaps</translation>
        </message>
        <message>
            <source>默认留空。短缺口只在两端有实测值时线性估算，估算结果单独保存。</source>
            <translation>Leave empty by default. Short gaps can be interpolated between measurements. Estimates are saved separately.</translation>
        </message>
        <message>
            <source>随样品保存文件路径和参数。重开项目时从源谱重算，导出结果可独立读取。</source>
            <translation>Save file paths and parameters with the sample. Reopening recomputes from source spectra. Exported results are self-contained.</translation>
        </message>
    </context>
    <context>
        <name>UiTheme</name>
        <message><source>警告 · %1</source><translation>Warning · %1</translation></message>
        <message><source>报错 · %1</source><translation>Error · %1</translation></message>
    </context>
    <context>
        <name>UiLanguage</name>
        <message><source>警告</source><translation>Warning</translation></message>
        <message><source>语言已切换，本次设置无法保存。</source><translation>The language changed, but the preference could not be saved.</translation></message>
    </context>
    <context>
        <name>Compute</name>
        <message><source>自动</source><translation>Automatic</translation></message>
        <message><source>自动 = 默认并发数 − 1</source><translation>Automatic = default concurrency minus 1</translation></message>
        <message><source>请求 %1 个计算线程，已限制为 %2。</source><translation>Requested %1 compute threads. Limited to %2.</translation></message>
    </context>
    <context>
        <name>CompareCanvas</name>
        <message>
            <source>平滑窗口超过谱线点数，请减小窗口或关闭平滑。</source>
            <translation>The smoothing window exceeds the spectrum length. Choose fewer points or turn smoothing off.</translation>
        </message>
        <message>
            <source>强度差</source>
            <translation>Intensity difference</translation>
        </message>
        <message>
            <source>归一化单位与参考谱不同，无法计算差谱。</source>
            <translation>The normalisation units differ from the reference. Choose matching units to subtract spectra.</translation>
        </message>
        <message>
            <source>与参考谱没有可计算差值的共同能量点。</source>
            <translation>No shared energy points are available for subtraction.</translation>
        </message>
        <message>
            <source>强度比</source>
            <translation>Intensity ratio</translation>
        </message>
        <message>
            <source>强度</source>
            <translation>Intensity</translation>
        </message>
        <message>
            <source>强度 (%/eV)</source>
            <translation>Intensity (%/eV)</translation>
        </message>
        <message>
            <source>强度 (eV⁻¹)</source>
            <translation>Intensity (eV⁻¹)</translation>
        </message>
        <message>
            <source>相对强度</source>
            <translation>Relative intensity</translation>
        </message>
        <message>
            <source>相对前边强度</source>
            <translation>Relative to pre-edge</translation>
        </message>
        <message>
            <source>跳高归一化强度</source>
            <translation>Edge-normalised intensity</translation>
        </message>
        <message>
            <source>跳高归一化</source>
            <translation>Edge jump</translation>
        </message>
        <message>
            <source>强度（按系列）</source>
            <translation>Intensity (per series)</translation>
        </message>
        <message>
            <source>未归一化</source>
            <translation>No normalisation</translation>
        </message>
        <message>
            <source>面积归一化</source>
            <translation>Area normalised</translation>
        </message>
        <message>
            <source>峰值归一化</source>
            <translation>Peak normalised</translation>
        </message>
        <message>
            <source>前边区归一化</source>
            <translation>Pre-edge normalised</translation>
        </message>
        <message>
            <source>源文件缺失。</source>
            <translation>The source file is missing.</translation>
        </message>
        <message>
            <source>源文件未读取。</source>
            <translation>The source file has not been read.</translation>
        </message>
        <message>
            <source>找不到通道 %1。</source>
            <translation>Channel %1 was not found.</translation>
        </message>
        <message>
            <source>能区覆盖率 %1%</source>
            <translation>Energy window coverage: %1%</translation>
        </message>
        <message>
            <source>请选择有效的参考系列。</source>
            <translation>Select a valid reference series.</translation>
        </message>
        <message>
            <source>参考谱在共同区间没有可用除数。</source>
            <translation>The reference spectrum has no usable divisor in the overlap.</translation>
        </message>
    </context>
    <context>
        <name>CompareExport</name>
        <message>
            <source>导出图参数无效。</source>
            <translation>The export settings are invalid.</translation>
        </message>
        <message>
            <source>图幅太小，请增大图宽、图高或减小字号。</source>
            <translation>Increase the figure width or height, or reduce the font size.</translation>
        </message>
        <message>
            <source>无法生成导出文件。</source>
            <translation>Could not create the export file.</translation>
        </message>
        <message>
            <source>图幅宽度必须在 30 至 400 mm 之间。</source>
            <translation>Figure width must be between 30 and 400 mm.</translation>
        </message>
        <message>
            <source>%1 · %2 条 · %3–%4 eV</source>
            <translation>%1 · %2 spectra · %3–%4 eV</translation>
        </message>
        <message>
            <source>能区组概览</source>
            <translation>Energy group overview</translation>
        </message>
    </context>
    <context>
        <name>CompareNormalization</name>
        <message>
            <source>实际拟合点须分别位于 E₀ 两侧，请调整区间或 E₀。</source>
            <translation>Fit points must be on opposite sides of E₀. Adjust the ranges or E₀.</translation>
        </message>
        <message>
            <source>边前、边后拟合区各需要至少两个能量点。</source>
            <translation>Each fit range needs at least two energy points.</translation>
        </message>
        <message>
            <source>两区之间未找到上升沿，请调整区间或手动输入 E₀。</source>
            <translation>No rising edge was found between the fit ranges. Adjust the ranges or enter E₀ manually.</translation>
        </message>
        <message>
            <source>E₀ 必须位于边前区和边后区之间。</source>
            <translation>E₀ must lie between the pre-edge and post-edge ranges.</translation>
        </message>
        <message>
            <source>边后二次拟合至少需要五个能量点，请扩大区间或降低阶数。</source>
            <translation>A quadratic post-edge fit needs at least five energy points. Widen the range or choose a lower order.</translation>
        </message>
        <message>
            <source>E₀ 处的拟合跳高过小或为负，请检查拟合区间和阶数。</source>
            <translation>The fitted edge jump at E₀ is too small or negative. Check the fit ranges and order.</translation>
        </message>
        <message>
            <source>拟合不稳定，请检查数据或扩大拟合区间。</source>
            <translation>The fit is unstable. Check the data or widen the fit ranges.</translation>
        </message>
        <message>
            <source>拟合需要有限的强度和严格递增的能量。</source>
            <translation>The fit requires finite intensities and strictly increasing energies.</translation>
        </message>
        <message>
            <source>归一化窗口或数据无效。</source>
            <translation>The normalization window or data is invalid.</translation>
        </message>
        <message>
            <source>谱线与能区窗口无重叠（覆盖率 0%）。</source>
            <translation>The spectrum does not overlap the energy window (0% coverage).</translation>
        </message>
        <message>
            <source>基线区间至少需要两个可拟合的能量点。</source>
            <translation>The baseline range needs at least two energy points for a fit.</translation>
        </message>
        <message>
            <source>边前区内没有可用能量点。</source>
            <translation>There are no usable energy points in the pre-edge range.</translation>
        </message>
        <message>
            <source>边后区内没有可用能量点。</source>
            <translation>There are no usable energy points in the post-edge range.</translation>
        </message>
        <message>
            <source>边前区必须位于边后区之前，两个区间不能重叠。</source>
            <translation>The pre-edge range must end before the post-edge range starts.</translation>
        </message>
        <message>
            <source>跳高必须为正，请检查边前、边后区间和基线。</source>
            <translation>The edge jump must be positive. Check the pre-edge and post-edge ranges and the baseline.</translation>
        </message>
        <message>
            <source>归一化除数为零或非有限值。</source>
            <translation>The normalization divisor is zero or non-finite.</translation>
        </message>
        <message>
            <source>归一化产生非有限值。</source>
            <translation>Normalization produced a non-finite value.</translation>
        </message>
    </context>
    <context>
        <name>CompareProject</name>
        <message>
            <source>数据比较</source>
            <translation>Data Comparison</translation>
        </message>
        <message>
            <source>项目字段无效：%1</source>
            <translation>Invalid project field: %1</translation>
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
            <source>仅支持 xri.compare.project 版本 1。</source>
            <translation>Only version 1 of xri.compare.project is supported.</translation>
        </message>
    </context>
    <context>
        <name>SpectrumFile</name>
        <message>
            <source>未找到能量列。请标注 Energy (eV)，或使用第一列为 eV 的无表头数值表。</source>
            <translation>No energy column found. Use an Energy (eV) header or a headerless table with eV in the first column.</translation>
        </message>
        <message>
            <source>无表头，按首列为能量 (eV) 读取。</source>
            <translation>No header. Reading column 1 as energy in eV.</translation>
        </message>
        <message>
            <source>已将能量从 keV 换算为 eV。</source>
            <translation>Energy converted from keV to eV.</translation>
        </message>
        <message>
            <source>CSV 第 %1 行引号格式错误或列数与表头不一致。</source>
            <translation>Invalid quoting or a column count that differs from the header on CSV line %1.</translation>
        </message>
        <message>
            <source>能量列表头重复。</source>
            <translation>The energy column header appears more than once.</translation>
        </message>
        <message>
            <source>缺少 Energy Transfer (eV) 或 Energy(eV) 列。</source>
            <translation>Missing the Energy Transfer (eV) or Energy(eV) column.</translation>
        </message>
        <message>
            <source>通道表头重复：%1</source>
            <translation>Duplicate channel header: %1</translation>
        </message>
        <message>
            <source>文件中没有数值强度通道。</source>
            <translation>The file has no numeric intensity channels.</translation>
        </message>
        <message>
            <source>缺少 Intensity，请选择数值通道。</source>
            <translation>The Intensity column is missing. Select a numeric channel.</translation>
        </message>
        <message>
            <source>跳过 %1/%2 行，非数值或非有限数据超过 1%。</source>
            <translation>Skipped %1 of %2 rows. More than 1% contain non-numeric or non-finite values.</translation>
        </message>
        <message>
            <source>已跳过 %1 行无效数据。</source>
            <translation>Invalid rows skipped: %1.</translation>
        </message>
        <message>
            <source>能量已按升序排序。</source>
            <translation>Energy values were sorted in ascending order.</translation>
        </message>
        <message>
            <source>重复能量点保留首行。</source>
            <translation>Only the first row for each duplicate energy was kept.</translation>
        </message>
        <message>
            <source>至少需要两个不同的有效能量点。</source>
            <translation>At least two distinct valid energy points are required.</translation>
        </message>
        <message>
            <source>能量列必须严格递增。</source>
            <translation>The energy column must be strictly increasing.</translation>
        </message>
    </context>
    <context>
        <name>compare::ProjectWindow</name>
        <message>
            <source>英文标题</source>
            <translation>English title</translation>
        </message>
        <message>
            <source>用于屏幕和导出的英文标题。清空可恢复自动标题，能区名称不变。</source>
            <translation>English title for on-screen and exported plots. Clear to restore the automatic title. The energy region keeps its original name.</translation>
        </message>
        <message>
            <source>标题请用英文，或清空以自动命名。</source>
            <translation>Enter an English title or clear the field for an automatic title.</translation>
        </message>
        <message>
            <source>标题过长。请缩短英文标题、增大图宽或减小字号。</source>
            <translation>The title is too long. Shorten it, widen the figure, or reduce the font size.</translation>
        </message>
        <message>
            <source>边前直线 · 边后阶数因谱而异</source>
            <translation>Linear pre-edge · Post-edge order varies</translation>
        </message>
        <message>
            <source>按 Larch 取点</source>
            <translation>Use Larch sampling</translation>
        </message>
        <message>
            <source>下限取不高于它的最近采样点，上限取最近采样点并排除该点。清除勾选时两端均包含。</source>
            <translation>Start at the last sample at or below the lower limit. Stop just before the sample nearest the upper limit. Clear to include both endpoints of the specified range.</translation>
        </message>
        <message>
            <source>常数</source>
            <translation>Constant</translation>
        </message>
        <message>
            <source>一次</source>
            <translation>Linear</translation>
        </message>
        <message>
            <source>二次</source>
            <translation>Quadratic</translation>
        </message>
        <message>
            <source>原谱与跳高拟合</source>
            <translation>Spectrum and edge jump fit</translation>
        </message>
        <message>
            <source>E₀ = %1 eV    边前 = %2    边后 = %3    跳高 = %4</source>
            <translation>E₀ = %1 eV    Pre-edge = %2    Post-edge = %3    Jump = %4</translation>
        </message>
        <message>
            <source>边前直线（%1 点） · 扣除边前后做%2拟合（%3 点） · 虚线为外推，橙色线段为跳高。</source>
            <translation>Linear pre-edge fit (%1 points) · %2 fit after pre-edge subtraction (%3 points). Dashed lines show extrapolations. The orange segment marks the edge jump.</translation>
        </message>
        <message>
            <source>按直线估计，边后区内扣除边前后的强度变化相当于跳高的 %1%。</source>
            <translation>After pre-edge subtraction, the linear trend across the post-edge range amounts to %1% of the edge jump.</translation>
        </message>
        <message>
            <source>保留旧算法。选“0–1（跳高）”改用吸收谱拟合。</source>
            <translation>This group uses the legacy method. Select “0–1 (edge jump)” to use the XAS fit.</translation>
        </message>
        <message>
            <source>边前直线 · 边后%1</source>
            <translation>Linear pre-edge · %1 post-edge</translation>
        </message>
        <message>
            <source>%1   E₀ %2 eV   跳高 %3</source>
            <translation>%1   E₀ %2 eV   Jump %3</translation>
        </message>
        <message>
            <source>E₀ = %1 eV
边前直线 · 边后%2
跳高 = %3</source>
            <translation>E₀ = %1 eV
Linear pre-edge · %2 post-edge
Jump = %3</translation>
        </message>
        <message>
            <source>导出当前能区图像</source>
            <translation>Export current energy region</translation>
        </message>
        <message>
            <source>图幅与分辨率</source>
            <translation>Size and resolution</translation>
        </message>
        <message>
            <source>单栏</source>
            <translation>Single column</translation>
        </message>
        <message>
            <source>双栏</source>
            <translation>Double column</translation>
        </message>
        <message>
            <source>宽屏演示</source>
            <translation>Widescreen</translation>
        </message>
        <message>
            <source>预设</source>
            <translation>Preset</translation>
        </message>
        <message>
            <source>图高</source>
            <translation>Height</translation>
        </message>
        <message>
            <source>分辨率</source>
            <translation>Resolution</translation>
        </message>
        <message>
            <source>图中文字与线条</source>
            <translation>Text and lines</translation>
        </message>
        <message>
            <source>图外下方</source>
            <translation>Below plot</translation>
        </message>
        <message>
            <source>图外右侧</source>
            <translation>Right of plot</translation>
        </message>
        <message>
            <source>图内左上</source>
            <translation>Inside, top left</translation>
        </message>
        <message>
            <source>图内右上</source>
            <translation>Inside, top right</translation>
        </message>
        <message>
            <source>隐藏</source>
            <translation>Hidden</translation>
        </message>
        <message>
            <source>显示归一化说明</source>
            <translation>Show normalization details</translation>
        </message>
        <message>
            <source>刻度字号</source>
            <translation>Tick font size</translation>
        </message>
        <message>
            <source>线宽倍数</source>
            <translation>Line scale</translation>
        </message>
        <message>
            <source>图例</source>
            <translation>Legend</translation>
        </message>
        <message>
            <source>保存为…</source>
            <translation>Save as…</translation>
        </message>
        <message>
            <source>图幅太小，请增大图宽、图高或减小字号。</source>
            <translation>Increase the figure width or height, or reduce the font size.</translation>
        </message>
        <message>
            <source>图例未完整显示。可增大图幅、调整图例位置或缩短英文图例。</source>
            <translation>The legend is cut off. Enlarge the figure, move the legend, or shorten the English labels.</translation>
        </message>
        <message>
            <source>图中标注使用英文。导出成功后，此能区会记住这些设置。</source>
            <translation>Figure labels are in English. This region will keep these settings after a successful export.</translation>
        </message>
        <message>
            <source>将配色应用到当前能区的所有谱。可用 Ctrl+Z 撤销。</source>
            <translation>Apply these colors to all spectra in this energy region. Press Ctrl+Z to undo.</translation>
        </message>
        <message>
            <source>蓝红</source>
            <translation>Blue / red</translation>
        </message>
        <message>
            <source>青紫</source>
            <translation>Teal / violet</translation>
        </message>
        <message>
            <source>蓝橙</source>
            <translation>Blue / orange</translation>
        </message>
        <message>
            <source>经典</source>
            <translation>Classic</translation>
        </message>
        <message>
            <source>配色</source>
            <translation>Palette</translation>
        </message>
        <message>
            <source>均值差（旧版）</source>
            <translation>Difference of means (legacy)</translation>
        </message>
        <message>
            <source>自动 · 逐条谱</source>
            <translation>Auto per spectrum</translation>
        </message>
        <message>
            <source>留空时在两区之间逐条寻找最大上升斜率。输入数值可为整组固定 E₀，使用平移后的能量。</source>
            <translation>Leave blank to find the maximum rising slope between the two ranges for each spectrum. Enter an energy on the shifted axis to fix E₀ for the group.</translation>
        </message>
        <message>
            <source>E₀ (eV)</source>
            <translation>E₀ (eV)</translation>
        </message>
        <message>
            <source>自动</source>
            <translation>Auto</translation>
        </message>
        <message>
            <source>拟合扣除边前直线后的强度。自动按边后区宽度选阶，低于 30 eV 用常数，低于 300 eV 用一次，其余用二次。</source>
            <translation>Fit the intensity after subtracting the pre-edge line. Auto uses a constant below 30 eV, a line from 30 to under 300 eV, and a quadratic for wider post-edge ranges.</translation>
        </message>
        <message>
            <source>边后拟合</source>
            <translation>Post-edge fit</translation>
        </message>
        <message>
            <source>查看原谱与拟合…</source>
            <translation>Inspect spectrum and fits…</translation>
        </message>
        <message>
            <source>请输入边前区和边后区之间的 E₀，或清空以自动确定。</source>
            <translation>Enter E₀ between the two fit ranges, or clear the field for automatic detection.</translation>
        </message>
        <message>
            <source>用于屏幕和导出的英文图例。清空可恢复自动名称，原始数据名称不变。</source>
            <translation>English legend label for on-screen and exported plots. Clear to restore the automatic label. The original name stays unchanged.</translation>
        </message>
        <message>
            <source>紫</source>
            <translation>Violet</translation>
        </message>
        <message>
            <source>金</source>
            <translation>Gold</translation>
        </message>
        <message>
            <source>深灰</source>
            <translation>Dark gray</translation>
        </message>
        <message>
            <source>自定义…</source>
            <translation>Custom…</translation>
        </message>
        <message>
            <source>英文图例</source>
            <translation>English label</translation>
        </message>
        <message>
            <source>图例请用英文，或清空以自动命名。</source>
            <translation>Use an English legend label, or clear the field for automatic naming.</translation>
        </message>
        <message>
            <source>已聚焦原能区。双击谱图可查看完整范围。</source>
            <translation>Showing the previous energy range. Double-click the plot for the full range.</translation>
        </message>
        <message>
            <source>数据比较正在处理其他任务，请稍后重试。</source>
            <translation>Comparison is busy. Please try again shortly.</translation>
        </message>
        <message>
            <source>没有可加入比较的有效谱线。</source>
            <translation>No valid curve to compare.</translation>
        </message>
        <message>
            <source>谱线包含无效数值或能量未严格递增。</source>
            <translation>Curve contains invalid values or energies that do not increase strictly.</translation>
        </message>
        <message>
            <source>无法打开当前比较能区。</source>
            <translation>Unable to open the current energy region.</translation>
        </message>
        <message>
            <source>与原能区没有交集，已在新能区加入 %1。</source>
            <translation>No overlap with the current region. Added %1 to a new region.</translation>
        </message>
        <message>
            <source>已加入数据比较 · %1</source>
            <translation>Added to comparison · %1</translation>
        </message>
        <message>
            <source>项目内谱线快照</source>
            <translation>Project spectrum snapshot</translation>
        </message>
        <message>
            <source>保留比较时的数值。更新分析后，可从谱线浏览器添加新结果。</source>
            <translation>The values are frozen at import. Add an updated result from the spectrum browser after reprocessing.</translation>
        </message>
        <message>
            <source>叠加原始点</source>
            <translation>Show original points</translation>
        </message>
        <message>
            <source>谱线浏览器</source>
            <translation>Spectrum browser</translation>
        </message>
        <message>
            <source>在叠加图和瀑布图上显示平滑前的数据点，与平滑曲线共用基线和归一化系数。</source>
            <translation>Show unsmoothed points in overlay and waterfall plots using the same baseline and normalization factor as the smoothed curve.</translation>
        </message>
        <message>
            <source>纵向偏移</source>
            <translation>Vertical offset</translation>
        </message>
        <message>
            <source>给所选谱线的能量加上此值，可将相对能量对齐到实验能量轴。</source>
            <translation>Add this value to the selected energy axis to align a relative scale with the other curves.</translation>
        </message>
        <message>
            <source>能量平移</source>
            <translation>Energy shift</translation>
        </message>
        <message>
            <source>关闭</source>
            <translation>Off</translation>
        </message>
        <message>
            <source>SG · %1 点</source>
            <translation>SG · %1 pts</translation>
        </message>
        <message>
            <source>二阶</source>
            <translation>Quadratic</translation>
        </message>
        <message>
            <source>三阶</source>
            <translation>Cubic</translation>
        </message>
        <message>
            <source>混合</source>
            <translation>Mixed</translation>
        </message>
        <message>
            <source>Savitzky–Golay 局部多项式平滑，仅作用于所选谱线，在归一化之前执行。导出保留原始值。</source>
            <translation>Savitzky–Golay local polynomial smoothing is applied only to the selected spectra before normalization. Exports retain the original values.</translation>
        </message>
        <message>
            <source>平滑</source>
            <translation>Smoothing</translation>
        </message>
        <message>
            <source>能区导航</source>
            <translation>Region list</translation>
        </message>
        <message>
            <source>当前能区图像…</source>
            <translation>Current region image…</translation>
        </message>
        <message>
            <source>当前能区数据…</source>
            <translation>Current region data…</translation>
        </message>
        <message>
            <source>全部能区…</source>
            <translation>All regions…</translation>
        </message>
        <message>
            <source>双击折叠能区导航</source>
            <translation>Double-click to collapse the region list</translation>
        </message>
        <message>
            <source>除以边前均值（旧版）</source>
            <translation>Divide by pre-edge mean (legacy)</translation>
        </message>
        <message>
            <source>该文件和通道已在当前能区。</source>
            <translation>This file and channel are already in this region.</translation>
        </message>
        <message>
            <source>删除能区</source>
            <translation>Delete region</translation>
        </message>
        <message>
            <source>删除选中的 %1 个能区？</source>
            <translation>Delete %1 selected region(s)?</translation>
        </message>
        <message>
            <source>先添加另一个能区。</source>
            <translation>Add another region first.</translation>
        </message>
        <message>
            <source>复制到其他能区</source>
            <translation>Copy to another region</translation>
        </message>
        <message>
            <source>共有能区 %1</source>
            <translation>Shared range %1</translation>
        </message>
        <message>
            <source>所选谱没有共有能区</source>
            <translation>No overlap between these spectra</translation>
        </message>
        <message>
            <source>%1 条谱保留了旧版的独立归一化设置。</source>
            <translation>%1 spectra retain individual legacy normalization settings.</translation>
        </message>
        <message>
            <source>能区 %1</source>
            <translation>Energy region %1</translation>
        </message>
        <message>
            <source>导入旧版比较文件</source>
            <translation>Import legacy comparison</translation>
        </message>
        <message>
            <source>旧版比较文件 (*.compare.json)</source>
            <translation>Legacy comparison (*.compare.json)</translation>
        </message>
        <message>
            <source>导入比较文件失败：%1</source>
            <translation>Could not import comparison — %1</translation>
        </message>
        <message>
            <source>未保存 · Ctrl+S</source>
            <translation>Unsaved · Ctrl+S</translation>
        </message>
        <message>
            <source>随主程序保存</source>
            <translation>Saved with XRI</translation>
        </message>
        <message>
            <source>能区</source>
            <translation>Range</translation>
        </message>
        <message>
            <source>样品浏览器</source>
            <translation>Sample browser</translation>
        </message>
        <message>
            <source>导入旧版比较文件…</source>
            <translation>Import legacy comparison…</translation>
        </message>
        <message><source>数据比较</source><translation>Data Comparison</translation></message>
        <message><source>按能区分组，比较归一化谱线、差谱和比值。</source><translation>Group spectra by energy range and compare normalized curves, differences and ratios.</translation></message>
        <message><source>导入谱文件…</source><translation>Import Spectra…</translation></message>
        <message><source>导入结果目录…</source><translation>Import Results Folder…</translation></message>
        <message>
            <source>导入预览 · 原始强度</source>
            <translation>Import preview · Raw intensity</translation>
        </message>
        <message>
            <source>%1 个能量点</source>
            <translation>%1 energy points</translation>
        </message>
        <message>
            <source>切换清单行可预览其他谱。点击「导入所选」后再应用归一化。</source>
            <translation>Select another row to preview its spectrum. Normalisation is applied after you click Import selected.</translation>
        </message>
        <message>
            <source>扫描 %1</source>
            <translation>Scans %1</translation>
        </message>
        <message>
            <source>晶体 %1</source>
            <translation>Crystal %1</translation>
        </message>
        <message>
            <source>模组 %1</source>
            <translation>Module %1</translation>
        </message>
        <message>
            <source>XRS 已按 I₀ 归一化</source>
            <translation>XRS normalised by I₀</translation>
        </message>
        <message>
            <source>XRS 未按 I₀ 归一化</source>
            <translation>XRS without I₀ normalisation</translation>
        </message>
        <message>
            <source>以此谱为参考作差</source>
            <translation>Subtract this spectrum</translation>
        </message>
        <message>
            <source>以此谱为参考求比值</source>
            <translation>Divide by this spectrum</translation>
        </message>
        <message>
            <source>只看选中</source>
            <translation>Isolate</translation>
        </message>
        <message>
            <source>显示全部</source>
            <translation>Show all</translation>
        </message>
        <message>
            <source>谱线 %1 / %2 · 显示 %3</source>
            <translation>Spectra %1 / %2 · %3 shown</translation>
        </message>
        <message>
            <source>也可直接拖入 XRI 结果文件夹或谱线文件</source>
            <translation>You can also drop XRI result folders or spectrum files here.</translation>
        </message>
        <message>
            <source>差谱</source>
            <translation>Difference</translation>
        </message>
        <message>
            <source>拖入结果文件夹或点击「添加谱」</source>
            <translation>Drop a result folder here or click Add Spectra</translation>
        </message>
        <message>
            <source>搜索谱名、晶体或扫描号  Ctrl+F</source>
            <translation>Name, crystal or scan  Ctrl+F</translation>
        </message>
        <message>
            <source>Ctrl 或 Shift 多选。按 Ctrl+A 选择搜索结果。</source>
            <translation>Use Ctrl or Shift to select several spectra. Press Ctrl+A to select all matches.</translation>
        </message>
        <message>
            <source>按 q 排序</source>
            <translation>Sort by q</translation>
        </message>
        <message>
            <source>按晶体平均 q 从小到大排列，缺少 q 的谱排在末尾。</source>
            <translation>Sort by increasing mean crystal q. Spectra without q values appear last.</translation>
        </message>
        <message>
            <source>%1 – %2 eV</source>
            <translation>%1 – %2 eV</translation>
        </message>
        <message>
            <source>%1 · %2 条 · %3</source>
            <translation>%1 · %2 spectra · %3</translation>
        </message>
        <message>
            <source>没有最近项目</source>
            <translation>No recent projects</translation>
        </message>
        <message>
            <source>未命名项目</source>
            <translation>Untitled project</translation>
        </message>
        <message>
            <source>打开项目</source>
            <translation>Open Project</translation>
        </message>
        <message>
            <source>XRICompare 项目 (*.compare.json)</source>
            <translation>XRICompare Projects (*.compare.json)</translation>
        </message>
        <message>
            <source>打开项目失败：%1</source>
            <translation>Could not open project: %1</translation>
        </message>
        <message>
            <source>操作仍在进行。</source>
            <translation>The operation is still running.</translation>
        </message>
        <message>
            <source>另存为</source>
            <translation>Save As</translation>
        </message>
        <message>
            <source>保存失败：%1</source>
            <translation>Save failed: %1</translation>
        </message>
        <message>
            <source>%1[*] — XRICompare</source>
            <translation>%1[*] — XRICompare</translation>
        </message>
        <message>
            <source>未保存</source>
            <translation>Unsaved</translation>
        </message>
        <message>
            <source>已保存</source>
            <translation>Saved</translation>
        </message>
        <message>
            <source>无法重新启动 XRICompare。</source>
            <translation>Could not restart XRICompare.</translation>
        </message>
        <message>
            <source>项目名称</source>
            <translation>Project Name</translation>
        </message>
        <message>
            <source>删除能区组</source>
            <translation>Delete groups</translation>
        </message>
        <message>
            <source>删除选中的 %1 个能区组？</source>
            <translation>Delete the %1 selected groups?</translation>
        </message>
        <message>
            <source>移除系列</source>
            <translation>Remove Series</translation>
        </message>
        <message>
            <source>移除选中的 %1 条谱？</source>
            <translation>Remove the %1 selected spectra?</translation>
        </message>
        <message>
            <source>先添加另一个能区组。</source>
            <translation>Add another energy group first.</translation>
        </message>
        <message>
            <source>已跳过 %1 条重复谱。</source>
            <translation>Skipped %1 duplicate spectra.</translation>
        </message>
        <message>
            <source>重命名</source>
            <translation>Rename</translation>
        </message>
        <message>
            <source>移除</source>
            <translation>Remove</translation>
        </message>
        <message>
            <source>复制到其他能区组</source>
            <translation>Copy to another group</translation>
        </message>
        <message>
            <source>量程需输入有效的下限和上限；对数 Y 下限须大于零。</source>
            <translation>Enter valid range limits. The lower Y limit must be positive for a log scale.</translation>
        </message>
        <message>
            <source>下限 (eV)</source>
            <translation>Lower (eV)</translation>
        </message>
        <message>
            <source>上限 (eV)</source>
            <translation>Upper (eV)</translation>
        </message>
        <message>
            <source>从文件夹添加谱</source>
            <translation>Add spectra from a folder</translation>
        </message>
        <message>
            <source>添加谱</source>
            <translation>Add Spectra</translation>
        </message>
        <message>
            <source>所有文件 (*)</source>
            <translation>All Files (*)</translation>
        </message>
        <message>
            <source>正在读取谱线…</source>
            <translation>Reading spectra…</translation>
        </message>
        <message>
            <source>已读取 %1</source>
            <translation>Read %1</translation>
        </message>
        <message>
            <source>读取失败：%1</source>
            <translation>Could not read %1</translation>
        </message>
        <message>
            <source>%1：%2</source>
            <translation>%1: %2</translation>
        </message>
        <message>
            <source>%1：已在组中</source>
            <translation>%1: already in group</translation>
        </message>
        <message>
            <source>%1：已添加</source>
            <translation>%1: added</translation>
        </message>
        <message>
            <source>%1 个源文件无法读取。</source>
            <translation>Could not read %1 source files.</translation>
        </message>
        <message>
            <source>已添加 %1 · 失败 %2 · 重复 %3</source>
            <translation>Added %1 · Failed %2 · Duplicates %3</translation>
        </message>
        <message>
            <source>源文件缺失。</source>
            <translation>The source file is missing.</translation>
        </message>
        <message>
            <source>未找到 spectrum_data.txt。</source>
            <translation>No spectrum_data.txt files found.</translation>
        </message>
        <message>
            <source>%1  ·  %2  ·  ⚠ %3</source>
            <translation>%1  ·  %2  ·  ⚠ %3</translation>
        </message>
        <message>
            <source>%1  ·  %2</source>
            <translation>%1  ·  %2</translation>
        </message>
        <message>
            <source>，有问题</source>
            <translation>, has issues</translation>
        </message>
        <message>
            <source>问题 (%1)</source>
            <translation>Issues (%1)</translation>
        </message>
        <message>
            <source>A = —</source>
            <translation>A = —</translation>
        </message>
        <message>
            <source>%1 条谱保留旧项目中的归一化覆盖。</source>
            <translation>%1 spectra use normalization overrides from the saved project.</translation>
        </message>
        <message>
            <source>参考谱</source>
            <translation>Reference</translation>
        </message>
        <message>
            <source>A = %1</source>
            <translation>A = %1</translation>
        </message>
        <message>
            <source>%1 条 · %2 缺失 · %3 未覆盖</source>
            <translation>%1 spectra · %2 missing · %3 uncovered</translation>
        </message>
        <message>
            <source>A(选中) = %1</source>
            <translation>A (selected) = %1</translation>
        </message>
        <message>
            <source>已选 %1 条</source>
            <translation>%1 selected</translation>
        </message>
        <message>
            <source>选择颜色</source>
            <translation>Choose color</translation>
        </message>
        <message>
            <source>覆盖率 %1%</source>
            <translation>Coverage %1%</translation>
        </message>
        <message>
            <source>选择导出目录</source>
            <translation>Select Export Folder</translation>
        </message>
        <message>
            <source>保存导出</source>
            <translation>Save Export</translation>
        </message>
        <message>
            <source>正在导出…</source>
            <translation>Exporting…</translation>
        </message>
        <message>
            <source>导出完成</source>
            <translation>Export complete</translation>
        </message>
        <message>
            <source>导出失败：%1</source>
            <translation>Export failed: %1</translation>
        </message>
        <message>
            <source>项目</source>
            <translation>Project</translation>
        </message>
        <message>
            <source>新建</source>
            <translation>New</translation>
        </message>
        <message>
            <source>打开…</source>
            <translation>Open…</translation>
        </message>
        <message>
            <source>最近项目</source>
            <translation>Recent Projects</translation>
        </message>
        <message>
            <source>另存为…</source>
            <translation>Save As…</translation>
        </message>
        <message>
            <source>项目设置…</source>
            <translation>Project Settings…</translation>
        </message>
        <message>
            <source>侧栏</source>
            <translation>Panels</translation>
        </message>
        <message>
            <source>能区组导航</source>
            <translation>Energy groups</translation>
        </message>
        <message>
            <source>检查器</source>
            <translation>Inspector</translation>
        </message>
        <message>
            <source>语言</source>
            <translation>Language</translation>
        </message>
        <message>
            <source>能区组</source>
            <translation>Energy Groups</translation>
        </message>
        <message>
            <source>从文件…</source>
            <translation>From Files…</translation>
        </message>
        <message>
            <source>从文件夹…</source>
            <translation>From Folder…</translation>
        </message>
        <message>
            <source>导出</source>
            <translation>Export</translation>
        </message>
        <message>
            <source>当前组图像…</source>
            <translation>Current Group Image…</translation>
        </message>
        <message>
            <source>当前组数据…</source>
            <translation>Current Group Data…</translation>
        </message>
        <message>
            <source>全部能区组…</source>
            <translation>All Energy Groups…</translation>
        </message>
        <message>
            <source>概览图…</source>
            <translation>Overview Image…</translation>
        </message>
        <message>
            <source>新建项目</source>
            <translation>New Project</translation>
        </message>
        <message>
            <source>叠加</source>
            <translation>Overlay</translation>
        </message>
        <message>
            <source>瀑布</source>
            <translation>Waterfall</translation>
        </message>
        <message>
            <source>比值</source>
            <translation>Ratio</translation>
        </message>
        <message>
            <source>概览</source>
            <translation>Overview</translation>
        </message>
        <message>
            <source>视图</source>
            <translation>View</translation>
        </message>
        <message>
            <source>瀑布间距</source>
            <translation>Waterfall offset</translation>
        </message>
        <message>
            <source>自动量程</source>
            <translation>Auto Scale</translation>
        </message>
        <message>
            <source>复位视图</source>
            <translation>Reset View</translation>
        </message>
        <message>
            <source>对数</source>
            <translation>Log Y</translation>
        </message>
        <message>
            <source>网格</source>
            <translation>Grid</translation>
        </message>
        <message>
            <source>对数 Y 的下限须大于零。</source>
            <translation>The lower Y limit must be positive for a log scale.</translation>
        </message>
        <message>
            <source>系列</source>
            <translation>Series</translation>
        </message>
        <message>
            <source>拖入 spectrum_data.txt 或点击「添加谱」</source>
            <translation>Drop spectrum_data.txt or click Add Spectra.</translation>
        </message>
        <message>
            <source>双击折叠能区组导航</source>
            <translation>Double-click to collapse energy groups.</translation>
        </message>
        <message>
            <source>双击折叠检查器</source>
            <translation>Double-click to collapse the inspector.</translation>
        </message>
        <message>
            <source>名称</source>
            <translation>Name</translation>
        </message>
        <message>
            <source>双击数值或色带精确输入。按 ↑ / ↓ 微调。</source>
            <translation>Double-click a range or band for exact limits. Press ↑ or ↓ to adjust.</translation>
        </message>
        <message>
            <source>窗口</source>
            <translation>Window</translation>
        </message>
        <message>
            <source>无</source>
            <translation>None</translation>
        </message>
        <message>
            <source>面积</source>
            <translation>Area</translation>
        </message>
        <message>
            <source>峰值</source>
            <translation>Peak</translation>
        </message>
        <message>
            <source>0–1（跳高）</source>
            <translation>0–1 (edge jump)</translation>
        </message>
        <message>
            <source>除以边前均值（旧项目）</source>
            <translation>Divide by pre-edge mean (legacy)</translation>
        </message>
        <message>
            <source>扣除边前直线，再除以边后与边前拟合曲线在 E₀ 处的高度差。峰值可以超过 1。</source>
            <translation>Subtract the pre-edge line, then divide by the difference between the two fitted curves at E₀. Peaks can exceed 1.</translation>
        </message>
        <message>
            <source>恢复默认边前、边后区间</source>
            <translation>Reset both edge ranges</translation>
        </message>
        <message>
            <source>拖动色带或双击区间调整能量范围。</source>
            <translation>Drag a band or double-click a range to adjust its limits.</translation>
        </message>
        <message>
            <source>跳高 = %1</source>
            <translation>Edge jump = %1</translation>
        </message>
        <message>
            <source>边前均值 = %1
边后均值 = %2
跳高 = %3</source>
            <translation>Pre-edge mean = %1
Post-edge mean = %2
Edge jump = %3</translation>
        </message>
        <message>
            <source>归一化</source>
            <translation>Normalization</translation>
        </message>
        <message>
            <source>百分比显示</source>
            <translation>Show as percent</translation>
        </message>
        <message>
            <source>高级</source>
            <translation>Advanced</translation>
        </message>
        <message>
            <source>随谱线确定窗口</source>
            <translation>Fit window to spectra</translation>
        </message>
        <message>
            <source>边前</source>
            <translation>Pre-edge</translation>
        </message>
        <message>
            <source>边后</source>
            <translation>Post-edge</translation>
        </message>
        <message>
            <source>扣除基线</source>
            <translation>Subtract baseline</translation>
        </message>
        <message>
            <source>基线窗口</source>
            <translation>Baseline window</translation>
        </message>
        <message>
            <source>轴</source>
            <translation>Axes</translation>
        </message>
        <message>
            <source>自动 · 下限, 上限</source>
            <translation>Auto · lower, upper</translation>
        </message>
        <message>
            <source>X 量程</source>
            <translation>X range</translation>
        </message>
        <message>
            <source>Y 量程</source>
            <translation>Y range</translation>
        </message>
        <message>
            <source>反转 X</source>
            <translation>Reverse X</translation>
        </message>
        <message>
            <source>自定义</source>
            <translation>Custom</translation>
        </message>
        <message>
            <source>图宽</source>
            <translation>Width</translation>
        </message>
        <message>
            <source>黑</source>
            <translation>Black</translation>
        </message>
        <message>
            <source>红</source>
            <translation>Red</translation>
        </message>
        <message>
            <source>蓝</source>
            <translation>Blue</translation>
        </message>
        <message>
            <source>绿</source>
            <translation>Green</translation>
        </message>
        <message>
            <source>品红</source>
            <translation>Magenta</translation>
        </message>
        <message>
            <source>橙</source>
            <translation>Orange</translation>
        </message>
        <message>
            <source>青</source>
            <translation>Cyan</translation>
        </message>
        <message>
            <source>通道</source>
            <translation>Channel</translation>
        </message>
        <message>
            <source>颜色</source>
            <translation>Color</translation>
        </message>
        <message>
            <source>偏移</source>
            <translation>Offset</translation>
        </message>
        <message>
            <source>显示系列</source>
            <translation>Show spectra</translation>
        </message>
        <message>
            <source>线型</source>
            <translation>Line style</translation>
        </message>
        <message>
            <source>圆</source>
            <translation>Circle</translation>
        </message>
        <message>
            <source>方</source>
            <translation>Square</translation>
        </message>
        <message>
            <source>三角</source>
            <translation>Triangle</translation>
        </message>
        <message>
            <source>菱形</source>
            <translation>Diamond</translation>
        </message>
        <message>
            <source>叉</source>
            <translation>Cross</translation>
        </message>
        <message>
            <source>十字</source>
            <translation>Plus</translation>
        </message>
        <message>
            <source>标记</source>
            <translation>Marker</translation>
        </message>
        <message>
            <source>线宽</source>
            <translation>Line Width</translation>
        </message>
        <message>
            <source>倍率</source>
            <translation>Scale</translation>
        </message>
        <message>
            <source>该文件和通道已在组中。</source>
            <translation>This file and channel are already in the group.</translation>
        </message>
        <message>
            <source>Ctrl+Z 撤销</source>
            <translation>Ctrl+Z to undo</translation>
        </message>
        <message>
            <source>重试</source>
            <translation>Retry</translation>
        </message>
        <message>
            <source>问题</source>
            <translation>Issues</translation>
        </message>
        <message>
            <source>选择格式</source>
            <translation>Select format</translation>
        </message>
        <message>
            <source>格式</source>
            <translation>Format</translation>
        </message>
        <message>
            <source>组内交集 %1</source>
            <translation>Group overlap %1</translation>
        </message>
        <message>
            <source>组内能区不相交</source>
            <translation>Spectra in this group do not overlap</translation>
        </message>
        <message>
            <source>正在扫描导入产物…</source>
            <translation>Scanning import files…</translation>
        </message>
        <message>
            <source>没有可列出的产物。</source>
            <translation>No files to review.</translation>
        </message>
        <message>
            <source>正在计算附件指纹…</source>
            <translation>Hashing attachments…</translation>
        </message>
        <message>
            <source>无法读取附件。</source>
            <translation>The attachment could not be read.</translation>
        </message>
        <message>
            <source>未归类</source>
            <translation>Unclassified</translation>
        </message>
        <message>
            <source>已导入 %1 条谱 · %2 个附件</source>
            <translation>Imported %1 spectra · %2 attachments</translation>
        </message>
        <message>
            <source>正在检查来源文件…</source>
            <translation>Checking the source file…</translation>
        </message>
        <message>
            <source>新文件中没有原来的通道。</source>
            <translation>The original channel is absent from the new file.</translation>
        </message>
        <message>
            <source>来源内容一致。</source>
            <translation>The source content is unchanged.</translation>
        </message>
        <message>
            <source>来源文件的 SHA256 已变化</source>
            <translation>The source file's SHA256 has changed</translation>
        </message>
        <message>
            <source>来源元数据已变化</source>
            <translation>The source metadata has changed</translation>
        </message>
        <message>
            <source>刷新数据</source>
            <translation>Refresh data</translation>
        </message>
        <message>
            <source>保留旧数据</source>
            <translation>Keep saved data</translation>
        </message>
        <message>
            <source>已保留旧数据。</source>
            <translation>The saved data was kept.</translation>
        </message>
        <message>
            <source>来源数据已刷新。</source>
            <translation>The source data was refreshed.</translation>
        </message>
        <message>
            <source>重新加载</source>
            <translation>Reload</translation>
        </message>
        <message>
            <source>请在导入清单中确认混用不同的列语义。</source>
            <translation>Confirm the mixed column quantities in the import review.</translation>
        </message>
    </context>
    <context>
        <name>compare::RootCanvas</name>
        <message>
            <source>能量 (eV)</source>
            <translation>Energy (eV)</translation>
        </message>
        <message>
            <source>参考谱 %1</source>
            <translation>Reference %1</translation>
        </message>
        <message>
            <source>另有 %1 条谱</source>
            <translation>+%1 more</translation>
        </message>
        <message>
            <source>归一化窗口</source>
            <translation>Normalization window</translation>
        </message>
        <message>
            <source>边前区窗口</source>
            <translation>Pre-edge window</translation>
        </message>
        <message>
            <source>边后区窗口</source>
            <translation>Post-edge window</translation>
        </message>
        <message>
            <source>基线窗口</source>
            <translation>Baseline window</translation>
        </message>
        <message>
            <source>能量损失 (eV)</source>
            <translation>Energy transfer (eV)</translation>
        </message>
        <message>
            <source>%1 – %2 eV</source>
            <translation>%1 – %2 eV</translation>
        </message>
        <message>
            <source>%1：%2</source>
            <translation>%1: %2</translation>
        </message>
        <message>
            <source>x = %1 eV, y = %2%3</source>
            <translation>x = %1 eV, y = %2%3</translation>
        </message>
    </context>
    <context>
        <name>CompareImport</name>
        <message>
            <source>目标能区</source>
            <translation>Target region</translation>
        </message>
        <message>
            <source>能区名称</source>
            <translation>Region name</translation>
        </message>
        <message>
            <source>当前能区</source>
            <translation>Current region</translation>
        </message>
        <message>
            <source>按模组拆分</source>
            <translation>Separate by module</translation>
        </message>
        <message>
            <source>按通道 / 晶体拆分</source>
            <translation>Separate by channel / crystal</translation>
        </message>
        <message>
            <source>按来源结果拆分</source>
            <translation>Separate by source result</translation>
        </message>
        <message>
            <source>新建能区…</source>
            <translation>New region…</translation>
        </message>
        <message>
            <source>整套选择</source>
            <translation>Select full set</translation>
        </message>
        <message>
            <source>重置筛选并勾选有效谱。总谱和模组谱放入当前能区，晶体谱按所属模组拆分。</source>
            <translation>Reset filters and check all valid spectra. Keep totals and module spectra in the current region. Separate crystals by their modules.</translation>
        </message>
        <message>
            <source>为所有已勾选的谱设置目标能区，包括被筛选隐藏的谱。</source>
            <translation>Set the target region for all checked spectra, including those hidden by filters.</translation>
        </message>
        <message>
            <source>总谱</source>
            <translation>Total</translation>
        </message>
        <message>
            <source>模组</source>
            <translation>Module</translation>
        </message>
        <message>
            <source>晶体</source>
            <translation>Crystal</translation>
        </message>
        <message>
            <source>当前组</source>
            <translation>Current group</translation>
        </message>
        <message>
            <source>按模组分组</source>
            <translation>By module</translation>
        </message>
        <message>
            <source>按通道 / 晶体分组</source>
            <translation>By channel / crystal</translation>
        </message>
        <message>
            <source>按来源结果分组</source>
            <translation>By source</translation>
        </message>
        <message>
            <source>有效谱</source>
            <translation>Valid spectra</translation>
        </message>
        <message>
            <source>其他</source>
            <translation>Other</translation>
        </message>
        <message>
            <source>全部</source>
            <translation>All</translation>
        </message>
        <message>
            <source>搜索名称、列名或路径</source>
            <translation>Search name, column or path</translation>
        </message>
        <message>
            <source>下限</source>
            <translation>Min</translation>
        </message>
        <message>
            <source>上限</source>
            <translation>Max</translation>
        </message>
        <message>
            <source>重置筛选</source>
            <translation>Reset filters</translation>
        </message>
        <message>
            <source>标准分组</source>
            <translation>Standard groups</translation>
        </message>
        <message>
            <source>重置筛选并选中整套有效谱。总谱和模组谱放入当前组，晶体按所属模组分组。</source>
            <translation>Reset filters and select the full set of valid spectra. Place the total and module spectra in the current group and group crystals by module.</translation>
        </message>
        <message>
            <source>只选筛选结果</source>
            <translation>Select matches only</translation>
        </message>
        <message>
            <source>加选</source>
            <translation>Add matches</translation>
        </message>
        <message>
            <source>清空</source>
            <translation>Clear</translation>
        </message>
        <message>
            <source>仅批量勾选有效谱，跳过重复数据。附件可单独勾选。</source>
            <translation>Bulk selection includes valid spectra and skips duplicates. Select attachments individually.</translation>
        </message>
        <message>
            <source>分配所选</source>
            <translation>Assign</translation>
        </message>
        <message>
            <source>为所有已勾选的谱设置目标组，包括被筛选隐藏的谱。</source>
            <translation>Set the target group for all checked spectra, including those hidden by filters.</translation>
        </message>
        <message>
            <source>所有模组</source>
            <translation>All modules</translation>
        </message>
        <message>
            <source>可见 %1/%2 · 已选 %3</source>
            <translation>%1/%2 shown · %3 selected</translation>
        </message>
        <message>
            <source>q 范围无效</source>
            <translation>Invalid q range</translation>
        </message>
        <message>
            <source>（隐藏 %1）</source>
            <translation> (%1 hidden)</translation>
        </message>
        <message>
            <source>谱叠</source>
            <translation>Spectrum stack</translation>
        </message>
        <message>
            <source>近边表</source>
            <translation>Near-edge table</translation>
        </message>
        <message>
            <source>附件</source>
            <translation>Attachment</translation>
        </message>
        <message>
            <source>未识别</source>
            <translation>Unrecognized</translation>
        </message>
        <message>
            <source>导入清单</source>
            <translation>Import review</translation>
        </message>
        <message>
            <source>名称</source>
            <translation>Name</translation>
        </message>
        <message>
            <source>类型</source>
            <translation>Type</translation>
        </message>
        <message>
            <source>能区 / 来源</source>
            <translation>Edge / source</translation>
        </message>
        <message>
            <source>点数</source>
            <translation>Points</translation>
        </message>
        <message>
            <source>能量范围</source>
            <translation>Energy range</translation>
        </message>
        <message>
            <source>列 / 量</source>
            <translation>Column / quantity</translation>
        </message>
        <message>
            <source>目标组</source>
            <translation>Target group</translation>
        </message>
        <message>
            <source>状态</source>
            <translation>Status</translation>
        </message>
        <message>
            <source>确认混用不同的列语义</source>
            <translation>Allow mixed quantities</translation>
        </message>
        <message>
            <source>导入所选</source>
            <translation>Import selected</translation>
        </message>
        <message>
            <source>由文件名和能量范围推断</source>
            <translation>Inferred from filename and energy range</translation>
        </message>
        <message>
            <source>组名</source>
            <translation>Group name</translation>
        </message>
        <message>
            <source>未归类</source>
            <translation>Unclassified</translation>
        </message>
        <message>
            <source>确认 %1</source>
            <translation>Confirm %1</translation>
        </message>
        <message>
            <source>新建组…</source>
            <translation>New group…</translation>
        </message>
        <message>
            <source>重复</source>
            <translation>Duplicate</translation>
        </message>
        <message>
            <source>扫描 %1</source>
            <translation>Scans %1</translation>
        </message>
        <message>
            <source>外部表</source>
            <translation>External</translation>
        </message>
        <message>
            <source>范围不相交</source>
            <translation>Energy ranges do not overlap</translation>
        </message>
        <message>
            <source>列语义混用</source>
            <translation>Mixed column quantities</translation>
        </message>
    </context>
    <context>
        <name>SpectrumImport</name>
        <message>
            <source>单晶体谱缺少 Intensity。</source>
            <translation>The crystal spectrum lacks an Intensity column.</translation>
        </message>
        <message>
            <source>逐晶体总表应使用 HB-A1 等晶体列名。</source>
            <translation>Use crystal IDs such as HB-A1 for column names in the crystal table.</translation>
        </message>
        <message>
            <source>与 spectrum_all_data.txt 中的同名晶体数据不同。</source>
            <translation>The data differ from the same crystal in spectrum_all_data.txt.</translation>
        </message>
        <message>
            <source>（单文件）</source>
            <translation> (separate file)</translation>
        </message>
        <message>
            <source>源文件缺失。</source>
            <translation>The source file is missing.</translation>
        </message>
        <message>
            <source>无法计算来源文件的 SHA256。</source>
            <translation>The source file's SHA256 could not be calculated.</translation>
        </message>
        <message>
            <source>读取期间来源文件已变化，请重新导入。</source>
            <translation>The source file changed while being read. Import it again.</translation>
        </message>
        <message>
            <source>有模组列但缺少 Intensity。</source>
            <translation>Module columns are present but Intensity is missing.</translation>
        </message>
        <message>
            <source>模组强度之和与 Intensity 不一致（%1 eV）。</source>
            <translation>The module sum differs from Intensity at %1 eV.</translation>
        </message>
        <message>
            <source>缺少 corrected 和 input 列。</source>
            <translation>Both corrected and input columns are missing.</translation>
        </message>
        <message>
            <source>完整</source>
            <translation>Complete</translation>
        </message>
        <message>
            <source>部分</source>
            <translation>Partial</translation>
        </message>
        <message>
            <source>推断</source>
            <translation>Inferred</translation>
        </message>
        <message>
            <source>组内序列的 I0 归一化设置不同，面积归一化不能消除其形状差异</source>
            <translation>I0 normalization settings differ within the group. Area normalization cannot remove differences in spectral shape.</translation>
        </message>
    </context>
    <context>
        <name>AirBackground</name>
        <message>
            <source>空气本底参数超出范围。</source>
            <translation>Air background settings are out of range.</translation>
        </message>
        <message>
            <source>请选择有效的独立空气空白扫描。</source>
            <translation>Select a valid, independent air blank scan.</translation>
        </message>
        <message>
            <source>能量点过多，空气本底矩阵超出内存限制。</source>
            <translation>Too many energy points for the air background matrix. The memory limit would be exceeded.</translation>
        </message>
        <message>
            <source>暗区含负值或非有限计数，请检查原始探测器数据。</source>
            <translation>Dark references contain negative or non-finite counts. Check the raw detector data.</translation>
        </message>
        <message>
            <source>可用暗区不足</source>
            <translation>Insufficient dark references</translation>
        </message>
        <message>
            <source>暗区计数不足或含无响应区域</source>
            <translation>Low dark counts or unresponsive regions</translation>
        </message>
        <message>
            <source>暗区不足或仅在光斑一侧</source>
            <translation>Too few dark references or all on one side of the spot</translation>
        </message>
        <message>
            <source>暗区 NMF 未收敛</source>
            <translation>Dark-region NMF failed to converge</translation>
        </message>
        <message>
            <source>空气本底估计出现无效值。</source>
            <translation>The estimated air background contains invalid values.</translation>
        </message>
        <message>
            <source>本底与扫描的能量点数不一致。</source>
            <translation>The background and scan have different numbers of energy points.</translation>
        </message>
        <message>
            <source>正在拟合暗区本底 · %1</source>
            <translation>Fitting dark references · %1</translation>
        </message>
        <message>
            <source>空气空白未覆盖扫描的入射能量范围：%1</source>
            <translation>The air blank does not cover the incident energies in %1.</translation>
        </message>
        <message>
            <source>空气空白与扫描的 %1 模组角度相差超过 0.1°。</source>
            <translation>The %1 module angles of the air blank and sample differ by more than 0.1°.</translation>
        </message>
        <message>
            <source>空气空白中有无效的本底计数。</source>
            <translation>The air blank contains invalid background counts.</translation>
        </message>
        <message>
            <source>空气空白须独立于弹性参考和样品扫描。</source>
            <translation>Use a separate air blank, distinct from the elastic and sample scans.</translation>
        </message>
        <message>
            <source>其他扫描缺少有效暗区</source>
            <translation>Another scan lacks valid dark references</translation>
        </message>
        <message>
            <source>空气本底或积分参数已改变，请重新提取扫描谱。</source>
            <translation>Air or integration settings changed. Extract the spectra again.</translation>
        </message>
        <message>
            <source>保留原谱：%1</source>
            <translation>Original retained · %1</translation>
        </message>
        <message>
            <source>同一晶体的扣除状态不一致，请一并提取所有扫描。</source>
            <translation>Inconsistent correction for the same crystal. Extract all scans together.</translation>
        </message>
        <message>
            <source>扣后均值为负，请核对本底</source>
            <translation>Negative mean after subtraction. Check the background.</translation>
        </message>
        <message>
            <source>所选晶体均无可用本底。请核对参照区或关闭空气扣除。</source>
            <translation>No selected crystal has a usable background. Check the references or disable air subtraction.</translation>
        </message>
    </context>
    <context>
        <name>AirBackgroundPanel</name>
        <message>
            <source>返回谱学</source>
            <translation>Back to spectroscopy</translation>
        </message>
        <message>
            <source> · 缺少角度记录，请人工核对</source>
            <translation> · Missing angles, verify manually</translation>
        </message>
        <message>
            <source>空气本底</source>
            <translation>Air background</translation>
        </message>
        <message>
            <source>关闭</source>
            <translation>Off</translation>
        </message>
        <message>
            <source>暗区先验 + NMF</source>
            <translation>Dark prior + NMF</translation>
        </message>
        <message>
            <source>实测空白</source>
            <translation>Measured blank</translation>
        </message>
        <message>
            <source>保护间距</source>
            <translation>Guard</translation>
        </message>
        <message>
            <source>参照带宽</source>
            <translation>Band width</translation>
        </message>
        <message>
            <source>组分数</source>
            <translation>Components</translation>
        </message>
        <message>
            <source>从所有晶体积分区域边缘向外避开的像素数。</source>
            <translation>Skip this many pixels outside each crystal aperture.</translation>
        </message>
        <message>
            <source>保护区外用于选择暗区的搜索宽度。</source>
            <translation>Search width outside the guard region.</translation>
        </message>
        <message>
            <source>只在参照区拟合非负谱形。未收敛时重试单组分。</source>
            <translation>Fit nonnegative spectra on the references only. Retry with one component if convergence fails.</translation>
        </message>
        <message>
            <source>相同几何、能量覆盖和曝光条件下的空白扫描</source>
            <translation>Blank with matching geometry, energy coverage and exposure</translation>
        </message>
        <message>
            <source>选择空白…</source>
            <translation>Choose blank…</translation>
        </message>
        <message>
            <source>扣除系数</source>
            <translation>Scale</translation>
        </message>
        <message>
            <source>本底乘以该系数后再扣除。默认 1，请依据独立校准设置。</source>
            <translation>Multiply the background by this factor before subtracting it. Use 1 unless independently calibrated.</translation>
        </message>
        <message>
            <source>查看参照区</source>
            <translation>View references</translation>
        </message>
        <message>
            <source>使用相同掩膜和归一化方式，按入射能量对齐。请核实气路、曝光与样品透射差异。</source>
            <translation>The blank uses the same mask and normalization, aligned by incident energy. Check the air path, exposure and sample transmission.</translation>
        </message>
        <message>
            <source>估计光斑周围的弥散本底。与光斑重合的空气信号需要独立空白。</source>
            <translation>Estimates diffuse background around the spot. Air signal coincident with the spot needs a separate blank.</translation>
        </message>
        <message>
            <source> · 未扣除 · </source>
            <translation> · Uncorrected · </translation>
        </message>
        <message>
            <source>无有效积分区域</source>
            <translation>No valid aperture</translation>
        </message>
        <message>
            <source>扣后负值 %1 / %2 点</source>
            <translation>%1 / %2 negative points after subtraction</translation>
        </message>
        <message>
            <source> · 均值为负，请核对本底</source>
            <translation> · Negative mean, check background</translation>
        </message>
        <message>
            <source>实测空白 · %1 · %2</source>
            <translation>Measured blank · %1 · %2</translation>
        </message>
        <message>
            <source>积分 %1 像素 · 参照 %2 像素 · NMF %3 组分 · 拟合相对残差 %4% · %5</source>
            <translation>Aperture %1 px · References %2 px · NMF components %3 · Relative residual %4% · %5</translation>
        </message>
        <message>
            <source> · 已降低组分数</source>
            <translation> · Component count reduced</translation>
        </message>
        <message>
            <source>残差为暗区计数矩阵的相对重构误差，不能用它判断空气扣除率。</source>
            <translation>The residual measures relative reconstruction error in the dark regions. It cannot quantify air removal.</translation>
        </message>
        <message>
            <source>%1 · %2 · x %3–%4, y %5–%6</source>
            <translation>%1 · %2 · x %3–%4, y %5–%6</translation>
        </message>
        <message>
            <source>暗区参照检查</source>
            <translation>Inspect dark references</translation>
        </message>
        <message>
            <source>扫描积分图 · 对数显示</source>
            <translation>Integrated scan · log display</translation>
        </message>
        <message>
            <source>橙色为积分区，青色为暗区参照</source>
            <translation>Orange aperture and cyan dark references</translation>
        </message>
        <message>
            <source>若青色区域覆盖其他光斑或亮尾，请调整保护间距与参照带宽，再重新提取。</source>
            <translation>If cyan covers other spots or bright tails, adjust the guard and band width, then extract again.</translation>
        </message>
        <message>
            <source>去空气散射</source>
            <translation>Remove Air Scattering</translation>
        </message>
        <message>
            <source>当前测量</source>
            <translation>Measurement</translation>
        </message>
        <message>
            <source>选择测量</source>
            <translation>Select measurement</translation>
        </message>
        <message>
            <source>谱学设置</source>
            <translation>Spectroscopy setup</translation>
        </message>
        <message>
            <source>在谱学中选择弹性参考、ROI 和样品扫描。</source>
            <translation>Choose the elastic reference, ROIs and sample scans in Spectroscopy.</translation>
        </message>
        <message>
            <source>空气散射扣除</source>
            <translation>Air scattering subtraction</translation>
        </message>
        <message>
            <source>扣除方法</source>
            <translation>Subtraction method</translation>
        </message>
        <message>
            <source>空白扫描文件</source>
            <translation>Blank scan file</translation>
        </message>
        <message>
            <source>选择独立空气空白扫描</source>
            <translation>Select a separate blank scan</translation>
        </message>
        <message>
            <source>扫描文件 (*.nxs *.h5 *.hdf5);;所有文件 (*)</source>
            <translation>Scan files (*.nxs *.h5 *.hdf5);;All files (*)</translation>
        </message>
        <message>
            <source>设置随当前测量保存。修改参数后需重新提取并叠加。</source>
            <translation>Settings are saved per measurement. After an edit, extract and combine again.</translation>
        </message>
        <message>
            <source>提取并扣除</source>
            <translation>Extract and subtract</translation>
        </message>
        <message>
            <source>取消计算</source>
            <translation>Cancel calculation</translation>
        </message>
        <message>
            <source>前往叠加</source>
            <translation>Go to combination</translation>
        </message>
        <message>
            <source>扫描</source>
            <translation>Scan</translation>
        </message>
        <message>
            <source>晶体</source>
            <translation>Crystal</translation>
        </message>
        <message>
            <source>上一晶体</source>
            <translation>Previous crystal</translation>
        </message>
        <message>
            <source>下一晶体</source>
            <translation>Next crystal</translation>
        </message>
        <message>
            <source>重置视图</source>
            <translation>Reset view</translation>
        </message>
        <message>
            <source>已选 %1 个扫描 · 有效 ROI %2 / 75</source>
            <translation>Scans selected %1 · Valid ROIs %2 / 75</translation>
        </message>
        <message>
            <source>弹性参考 %1</source>
            <translation>Elastic reference %1</translation>
        </message>
        <message>
            <source>保留未扣除空气散射的扫描谱。可选暗区估计或独立空白扫描。</source>
            <translation>Leave the scan uncorrected, estimate from dark regions or use a separate blank scan.</translation>
        </message>
        <message>
            <source>前往谱学设置</source>
            <translation>Open spectroscopy setup</translation>
        </message>
        <message>
            <source>请先在谱学中完成当前编辑。</source>
            <translation>Finish editing in Spectroscopy first.</translation>
        </message>
        <message>
            <source>先在谱学中添加测量，选择弹性参考、ROI 和样品扫描。</source>
            <translation>Add a measurement in Spectroscopy and select an elastic reference, ROIs and sample scans.</translation>
        </message>
        <message>
            <source>请在谱学中检查弹性参考、ROI 和勾选的样品扫描。</source>
            <translation>Check the elastic reference, ROIs and selected sample scans in Spectroscopy.</translation>
        </message>
        <message>
            <source>检查像素掩膜</source>
            <translation>Review pixel masks</translation>
        </message>
        <message>
            <source>像素掩膜已修改。请先在谱学中完成掩膜计算。</source>
            <translation>The masks changed. Recalculate them in Spectroscopy first.</translation>
        </message>
        <message>
            <source>计算弹性峰</source>
            <translation>Fit elastic peaks</translation>
        </message>
        <message>
            <source>先完成弹性标定，再按当前设置提取扫描谱。</source>
            <translation>Fit the elastic peaks first, then extract spectra with the current settings.</translation>
        </message>
        <message>
            <source>提取未扣谱</source>
            <translation>Extract without subtraction</translation>
        </message>
        <message>
            <source>请先选择与样品扫描匹配的独立空白文件。</source>
            <translation>Choose a separate blank file matching the sample scans.</translation>
        </message>
        <message>
            <source>点击「提取并扣除」查看扣前、空气本底和扣后谱。</source>
            <translation>Choose Extract and subtract to compare the input, air background and corrected spectra.</translation>
        </message>
        <message>
            <source>选择扣除方法，或点击「提取未扣谱」查看原始积分结果。</source>
            <translation>Select a method or choose Extract without subtraction to inspect the integrated signal.</translation>
        </message>
        <message>
            <source>正在处理当前测量…</source>
            <translation>Processing measurement…</translation>
        </message>
        <message>
            <source>返回谱线</source>
            <translation>Back to spectra</translation>
        </message>
        <message>
            <source>扣前</source>
            <translation>Before</translation>
        </message>
        <message>
            <source>保留原谱</source>
            <translation>Original retained</translation>
        </message>
        <message>
            <source>未扣除</source>
            <translation>Uncorrected</translation>
        </message>
        <message>
            <source>扣后</source>
            <translation>After</translation>
        </message>
        <message>
            <source>空气散射扣除已关闭，显示当前积分谱。</source>
            <translation>Air scattering subtraction is off. Showing the integrated signal.</translation>
        </message>
        <message>
            <source>逐晶体谱本底</source>
            <translation>Per-crystal Spectrum Background</translation>
        </message>
    </context>
    <context>
        <name>SampleStore</name>
        <message>
            <source>项目中的样品目录无效：%1</source>
            <translation>Invalid sample folder in project: %1</translation>
        </message>
        <message>
            <source>项目清单不完整。</source>
            <translation>The project manifest is incomplete.</translation>
        </message>
        <message>
            <source>项目工作区目录无效。</source>
            <translation>Invalid project workspace folder.</translation>
        </message>
        <message>
            <source>项目日志无效。</source>
            <translation>The project log is invalid.</translation>
        </message>
        <message>
            <source>请选择 XRI 项目或旧版工作区文件。</source>
            <translation>Choose an XRI project or a legacy workspace file.</translation>
        </message>
        <message>
            <source>无法创建项目工作区：%1</source>
            <translation>Cannot create the project workspace: %1</translation>
        </message>
        <message>
            <source>无法复制项目结果：%1</source>
            <translation>Cannot copy project results: %1</translation>
        </message>
        <message>
            <source>请选择扩展名为 .xri 的项目文件。</source>
            <translation>Choose a project file with the .xri extension.</translation>
        </message>
        <message>
            <source>请为新项目选择独立的工作区位置：%1</source>
            <translation>Choose a separate location for the new project's workspace: %1</translation>
        </message>
        <message>
            <source>保存项目 %1</source>
            <translation>Saved project %1</translation>
        </message>
        <message>
            <source>项目已保存，未覆盖工作区内的其他日志文件。</source>
            <translation>Project saved. Another log file exists in the workspace and was left intact.</translation>
        </message>
        <message>
            <source>数据比较记录无效。</source>
            <translation>Invalid comparison record.</translation>
        </message>
        <message>
            <source>无法读取 JSON 文件 %1。</source>
            <translation>Cannot read JSON file %1.</translation>
        </message>
        <message>
            <source>样品缺少名称或标识。</source>
            <translation>The sample needs a name and an ID.</translation>
        </message>
        <message>
            <source>样品「%1」中的 %2 数据无效。</source>
            <translation>Invalid %2 data for sample “%1”.</translation>
        </message>
        <message>
            <source>样品的 ROI 清单无效。</source>
            <translation>Invalid ROI list for this sample.</translation>
        </message>
        <message>
            <source>数据浏览器的扫描清单无效。</source>
            <translation>The scan list in the data browser is invalid.</translation>
        </message>
        <message>
            <source>样品的谱学测量清单无效。</source>
            <translation>Invalid spectroscopy measurements for this sample.</translation>
        </message>
        <message>
            <source>当前测量不属于这个样品。</source>
            <translation>The current measurement does not belong to this sample.</translation>
        </message>
        <message>
            <source>不能写入这个位置：%1</source>
            <translation>Cannot write to %1</translation>
        </message>
        <message>
            <source>文件正被使用，请稍后再试：%1</source>
            <translation>The file is in use. Try again later. %1</translation>
        </message>
        <message>
            <source>目标已存在，请选择新文件名：%1</source>
            <translation>Choose a different file name. %1 already exists.</translation>
        </message>
        <message>
            <source>文件已在其他窗口中更改，请另存副本：%1</source>
            <translation>Another window changed %1. Save a copy.</translation>
        </message>
        <message>
            <source>原文件已移动，请另存副本：%1</source>
            <translation>The original file moved. Save a copy of %1.</translation>
        </message>
        <message>
            <source>保存失败，以下文件未能恢复：%1</source>
            <translation>Save failed. These files could not be restored. %1</translation>
        </message>
        <message>
            <source>样品文件名无效。</source>
            <translation>Invalid sample file name.</translation>
        </message>
        <message>
            <source>缺少当前样品。</source>
            <translation>No current sample.</translation>
        </message>
        <message>
            <source>样品名称、标识或保存路径重复：%1</source>
            <translation>Duplicate sample name, ID or file path — %1</translation>
        </message>
        <message>
            <source>样品结果目录不可用：%1</source>
            <translation>Sample output directory unavailable — %1</translation>
        </message>
        <message>
            <source>样品 1</source>
            <translation>Sample 1</translation>
        </message>
        <message>
            <source>工作区中的样品路径无效：%1</source>
            <translation>Invalid sample path in the workspace — %1</translation>
        </message>
        <message>
            <source>工作区中的样品与文件不匹配：%1</source>
            <translation>The workspace and sample file IDs do not match. %1</translation>
        </message>
        <message>
            <source>请选择 XRI 样品或工作区文件。</source>
            <translation>Choose an XRI sample or workspace file.</translation>
        </message>
        <message>
            <source>样品目录不能是链接。</source>
            <translation>The samples folder cannot be a symbolic link.</translation>
        </message>
        <message>
            <source>样品文件必须放在工作区的 samples 目录内。</source>
            <translation>Sample files must be in the samples folder of the workspace.</translation>
        </message>
    </context>
    <context>
        <name>SampleCatalog</name>
        <message>
            <source>无法创建项目谱线预览目录。</source>
            <translation>Cannot create a preview folder for project spectra.</translation>
        </message>
        <message>
            <source>读取期间能量轴或晶体列表发生变化。</source>
            <translation>The energy axis or the crystal list changed while reading the spectrum.</translation>
        </message>
        <message>
            <source>目录不可用：%1</source>
            <translation>Directory unavailable — %1</translation>
        </message>
        <message>
            <source>文件缺失</source>
            <translation>Missing file</translation>
        </message>
        <message>
            <source>无法读取</source>
            <translation>Unreadable</translation>
        </message>
        <message>
            <source>缺少能量列或信号列</source>
            <translation>Missing energy or signal column</translation>
        </message>
    </context>
    <context>
        <name>SampleBrowser</name>
        <message>
            <source>谱线来源</source>
            <translation>Spectrum sources</translation>
        </message>
        <message>
            <source>样品 / 来源</source>
            <translation>Sample / source</translation>
        </message>
        <message>
            <source>全部来源  (%1)</source>
            <translation>All sources  (%1)</translation>
        </message>
        <message>
            <source>%1 个来源  ·  显示 %2 / %3 项</source>
            <translation>%1 sources  ·  %2 of %3 entries</translation>
        </message>
        <message>
            <source>已勾选 %1 项 · %2 个来源</source>
            <translation>%1 selected · %2 sources</translation>
        </message>
        <message>
            <source>返回工作区</source>
            <translation>Workspace</translation>
        </message>
        <message>
            <source>正在读取项目和目录中的谱线…</source>
            <translation>Reading spectra from the project and folder…</translation>
        </message>
        <message>
            <source>谱文件</source>
            <translation>Spectrum file</translation>
        </message>
        <message>
            <source>项目内 · 原始谱</source>
            <translation>Project · Original</translation>
        </message>
        <message>
            <source>项目内 · 扣背景谱</source>
            <translation>Project · Background-subtracted</translation>
        </message>
        <message>
            <source>项目内 · %1 · %2</source>
            <translation>Project · %1 · %2</translation>
        </message>
        <message>
            <source>原始谱</source>
            <translation>Original</translation>
        </message>
        <message>
            <source>扣背景谱</source>
            <translation>Background-subtracted</translation>
        </message>
        <message>
            <source>导入谱文件…</source>
            <translation>Import spectra…</translation>
        </message>
        <message>
            <source>实验谱和计算谱可一起导入。无表头时第一列按能量 (eV) 读取，其他列作为信号。</source>
            <translation>Measured and calculated spectra can be imported together. For headerless tables, the first column is energy (eV) and the other columns are signals.</translation>
        </message>
        <message>
            <source>默认目录</source>
            <translation>Default folder</translation>
        </message>
        <message>
            <source>仅看已勾选</source>
            <translation>Checked only</translation>
        </message>
        <message>
            <source>临时显示所有样品中已勾选的谱线，再次点击恢复筛选。</source>
            <translation>Show checked spectra across all samples. Click again to restore your filters.</translation>
        </message>
        <message>
            <source>检索样品、能区、扫描号或路径  Ctrl+F</source>
            <translation>Find sample, edge, scan or path  Ctrl+F</translation>
        </message>
        <message>
            <source>空气背景</source>
            <translation>Air background</translation>
        </message>
        <message>
            <source>全部晶体</source>
            <translation>All crystals</translation>
        </message>
        <message>
            <source>目录中没有找到可比较的谱线。
可切换目录，或先在谱学中保存总谱或近边谱。</source>
            <translation>No comparable spectra found in this folder.
Choose another folder or save a total or near-edge spectrum in Spectroscopy.</translation>
        </message>
        <message>
            <source>数据比较</source>
            <translation>Data Comparison</translation>
        </message>
        <message>
            <source>谱线目录</source>
            <translation>Spectrum folder</translation>
        </message>
        <message>
            <source>选择工作区或谱学结果目录，也可将目录拖到此处</source>
            <translation>Choose a workspace or spectrum folder, or drop a folder here</translation>
        </message>
        <message>
            <source>选择目录…</source>
            <translation>Browse…</translation>
        </message>
        <message>
            <source>刷新</source>
            <translation>Refresh</translation>
        </message>
        <message>
            <source>重新扫描目录及其子目录  (F5)</source>
            <translation>Rescan this folder and its subfolders  (F5)</translation>
        </message>
        <message>
            <source>当前工作区</source>
            <translation>Workspace</translation>
        </message>
        <message>
            <source>导入文件…</source>
            <translation>Add files…</translation>
        </message>
        <message>
            <source>导入旧版比较…</source>
            <translation>Import legacy…</translation>
        </message>
        <message>
            <source>样品</source>
            <translation>Samples</translation>
        </message>
        <message>
            <source>检索样品、能区、扫描号或文件名  Ctrl+F</source>
            <translation>Find sample, edge, scan or file  Ctrl+F</translation>
        </message>
        <message>
            <source>全部类型</source>
            <translation>All types</translation>
        </message>
        <message>
            <source>测量</source>
            <translation>Measurement</translation>
        </message>
        <message>
            <source>类型</source>
            <translation>Type</translation>
        </message>
        <message>
            <source>扫描号 / 文件</source>
            <translation>Scan / File</translation>
        </message>
        <message>
            <source>修改时间</source>
            <translation>Modified</translation>
        </message>
        <message>
            <source>原始预览</source>
            <translation>Preview</translation>
        </message>
        <message>
            <source>切换预览列，导入时可再次选择。</source>
            <translation>Change the preview channel. You can choose again when importing.</translation>
        </message>
        <message>
            <source>选中谱线查看预览</source>
            <translation>Select a spectrum to preview it</translation>
        </message>
        <message>
            <source>勾选可见项</source>
            <translation>Check visible</translation>
        </message>
        <message>
            <source>清空勾选</source>
            <translation>Clear checks</translation>
        </message>
        <message>
            <source>返回当前比较</source>
            <translation>Back to comparison</translation>
        </message>
        <message>
            <source>比较所选</source>
            <translation>Compare checked</translation>
        </message>
        <message>
            <source>在导入清单中确认通道和能区，双击谱线也可进入。</source>
            <translation>Review channels and energy ranges before importing. Double-click a spectrum to continue.</translation>
        </message>
        <message>
            <source>选择样品或谱学结果目录</source>
            <translation>Choose a sample or spectrum folder</translation>
        </message>
        <message>
            <source>添加谱</source>
            <translation>Add spectra</translation>
        </message>
        <message>
            <source>所有文件 (*)</source>
            <translation>All files (*)</translation>
        </message>
        <message>
            <source>导入旧版比较文件</source>
            <translation>Import legacy comparison</translation>
        </message>
        <message>
            <source>旧版比较文件 (*.compare.json)</source>
            <translation>Legacy comparison (*.compare.json)</translation>
        </message>
        <message>
            <source>无法读取所选目录</source>
            <translation>Cannot read the selected folder</translation>
        </message>
        <message>
            <source>正在扫描样品目录…</source>
            <translation>Scanning sample folders…</translation>
        </message>
        <message>
            <source>总谱</source>
            <translation>Total</translation>
        </message>
        <message>
            <source>近边谱</source>
            <translation>Near edge</translation>
        </message>
        <message>
            <source>逐晶体</source>
            <translation>Crystals</translation>
        </message>
        <message>
            <source>其他谱</source>
            <translation>Other</translation>
        </message>
        <message>
            <source>全部样品  (%1)</source>
            <translation>All samples  (%1)</translation>
        </message>
        <message>
            <source>选择样品目录或拖入结果文件夹。
程序会自动查找子目录中的谱线。</source>
            <translation>Choose a sample folder or drop a results folder here.
Subfolders are included automatically.</translation>
        </message>
        <message>
            <source>目录中没有找到可比较的谱线。
可切换目录，或先在谱学中保存总谱或近边谱文本。</source>
            <translation>No spectra found.
Choose another folder or save a total or near-edge text spectrum in Spectroscopy.</translation>
        </message>
        <message>
            <source>没有符合条件的谱线。请切换样品或调整筛选条件。</source>
            <translation>No matching spectra. Choose another sample or adjust the filters.</translation>
        </message>
        <message>
            <source>%1 个样品  ·  显示 %2 / %3 个文件</source>
            <translation>%1 samples  ·  Showing %2 / %3 files</translation>
        </message>
        <message>
            <source>  ·  %1 项异常</source>
            <translation>  ·  %1 issues</translation>
        </message>
        <message>
            <source>已勾选 %1 个文件 · %2 个样品</source>
            <translation>%1 files checked · %2 samples</translation>
        </message>
        <message>
            <source>正在读取谱线…</source>
            <translation>Reading spectrum…</translation>
        </message>
        <message>
            <source>没有可预览的数值列。</source>
            <translation>No numeric channels to preview.</translation>
        </message>
        <message>
            <source>能量 (eV)</source>
            <translation>Energy (eV)</translation>
        </message>
        <message>
            <source>信号</source>
            <translation>Signal</translation>
        </message>
        <message>
            <source>%1 – %2 eV  ·  %3 个点  ·  %4 列</source>
            <translation>%1 – %2 eV  ·  %3 points  ·  %4 channels</translation>
        </message>
    </context>
    <context>
        <name>SpectroscopySession</name>
        <message>
            <source>谱学结果快照中的数据尺寸或通道无效。</source>
            <translation>Invalid saved spectral data dimensions or channels.</translation>
        </message>
        <message>
            <source>已恢复原始谱、背景拟合与扣背景谱。</source>
            <translation>Restored original spectra, background fits and corrected spectra.</translation>
        </message>
        <message>
            <source>已恢复标定、扫描和原始谱。</source>
            <translation>Restored calibration, scans and original spectra.</translation>
        </message>
        <message>
            <source>分析结果快照不完整、已损坏或版本不受支持。</source>
            <translation>Saved analysis data is incomplete, damaged or from an unsupported version.</translation>
        </message>
    </context>
    <context>
        <name>prediction::PredictionPage</name>
        <message>
            <source>截面文件</source>
            <translation>Cross-section file</translation>
        </message>
        <message>
            <source>截面来源</source>
            <translation>Source</translation>
        </message>
        <message>
            <source>预测</source>
            <translation>Predict</translation>
        </message>
        <message>
            <source>截面谱</source>
            <translation>Cross Section</translation>
        </message>
        <message>
            <source>分壳层</source>
            <translation>Subshells</translation>
        </message>
        <message>
            <source>总截面</source>
            <translation>Total</translation>
        </message>
        <message>
            <source>芯电子</source>
            <translation>Core</translation>
        </message>
        <message>
            <source>价电子</source>
            <translation>Valence</translation>
        </message>
        <message>
            <source>壳层</source>
            <translation>Shell</translation>
        </message>
        <message>
            <source>导入截面谱</source>
            <translation>Import Cross Section Spectrum</translation>
        </message>
        <message>
            <source>原子配比</source>
            <translation>Stoichiometry</translation>
        </message>
        <message>
            <source>散射角 2θ (°)</source>
            <translation>Scattering 2θ (°)</translation>
        </message>
        <message>
            <source>步长 (eV)</source>
            <translation>Step (eV)</translation>
        </message>
        <message>
            <source>垂直偏振 (%)</source>
            <translation>Perpendicular (%)</translation>
        </message>
        <message>
            <source>电场垂直于散射面的强度占比。</source>
            <translation>Fraction of incident intensity polarized perpendicular to the scattering plane.</translation>
        </message>
        <message>
            <source>截面单位</source>
            <translation>Cross Section Unit</translation>
        </message>
        <message>
            <source>未导入</source>
            <translation>No file imported</translation>
        </message>
        <message>
            <source>请填写有效的参数 %1。</source>
            <translation>Enter a valid value for %1.</translation>
        </message>
        <message>
            <source>%1 点 · %2–%3 eV</source>
            <translation>%1 points · %2–%3 eV</translation>
        </message>
        <message>
            <source>计数率 (counts/s)</source>
            <translation>Count rate (counts/s)</translation>
        </message>
        <message>
            <source>截面 (%1)</source>
            <translation>Cross section (%1)</translation>
        </message>
        <message>
            <source>能量 (eV)</source>
            <translation>Energy (eV)</translation>
        </message>
        <message>
            <source>导出谱</source>
            <translation>Export Spectrum</translation>
        </message>
        <message>
            <source>表格 (*.tsv)</source>
            <translation>Table (*.tsv)</translation>
        </message>
        <message>
            <source>请选择与截面文件不同的导出路径。</source>
            <translation>Choose an export path different from the cross-section file.</translation>
        </message>
        <message>
            <source>导入截面…</source>
            <translation>Import table…</translation>
        </message>
        <message>
            <source>按当前参数计算谱线 (Ctrl+Enter)</source>
            <translation>Calculate with current settings (Ctrl+Enter)</translation>
        </message>
        <message>
            <source>导出谱…</source>
            <translation>Export…</translation>
        </message>
        <message>
            <source>加入数据比较</source>
            <translation>Add to Comparison</translation>
        </message>
        <message>
            <source>计数率</source>
            <translation>Count rate</translation>
        </message>
        <message>
            <source>显示内容</source>
            <translation>Display</translation>
        </message>
        <message>
            <source>总截面与分量</source>
            <translation>Total and components</translation>
        </message>
        <message>
            <source>截面分量</source>
            <translation>Component</translation>
        </message>
        <message>
            <source>复位谱图</source>
            <translation>Reset plot</translation>
        </message>
        <message>
            <source>谱线名称</source>
            <translation>Curve name</translation>
        </message>
        <message>
            <source>留空时按当前参数和所选分量命名。</source>
            <translation>Leave blank to use the parameters and selected component.</translation>
        </message>
        <message>
            <source>材料与散射几何</source>
            <translation>Composition and geometry</translation>
        </message>
        <message>
            <source>用元素符号和原子数表示配比，例如 C:2, H:4, O:2。</source>
            <translation>Enter symbols and atom counts, e.g. C:2, H:4, O:2.</translation>
        </message>
        <message>
            <source>分析器能量 (keV)</source>
            <translation>Analyzer (keV)</translation>
        </message>
        <message>
            <source>能损下限 (eV)</source>
            <translation>Min. loss (eV)</translation>
        </message>
        <message>
            <source>能损上限 (eV)</source>
            <translation>Max. loss (eV)</translation>
        </message>
        <message>
            <source>价电子截止 (eV)</source>
            <translation>Valence cutoff (eV)</translation>
        </message>
        <message>
            <source>结合能低于此值的壳层计入价电子分量。</source>
            <translation>Shells with lower binding energy contribute to the valence curve.</translation>
        </message>
        <message>
            <source>双微分截面</source>
            <translation>Differential cross section</translation>
        </message>
        <message>
            <source>两列文本，第一列为能量 (eV)，第二列为非负截面。能量须严格递增。</source>
            <translation>Two columns with increasing energy (eV) followed by a nonnegative cross section.</translation>
        </message>
        <message>
            <source>计算计数率</source>
            <translation>Calculate count rate</translation>
        </message>
        <message>
            <source>实验条件</source>
            <translation>Experimental settings</translation>
        </message>
        <message>
            <source>入射通量 (光子/s)</source>
            <translation>Flux (photons/s)</translation>
        </message>
        <message>
            <source>立体角 (sr)</source>
            <translation>Solid angle (sr)</translation>
        </message>
        <message>
            <source>能量带宽 (eV)</source>
            <translation>Bandwidth (eV)</translation>
        </message>
        <message>
            <source>数密度 (cm⁻³)</source>
            <translation>Density (cm⁻³)</translation>
        </message>
        <message>
            <source>厚度 (cm)</source>
            <translation>Thickness (cm)</translation>
        </message>
        <message>
            <source>样品几何系数</source>
            <translation>Sample factor</translation>
        </message>
        <message>
            <source>分析器反射率</source>
            <translation>Reflectivity</translation>
        </message>
        <message>
            <source>探测效率</source>
            <translation>Detector efficiency</translation>
        </message>
        <message>
            <source>必填</source>
            <translation>Required</translation>
        </message>
        <message>
            <source>DABAX 用原子轮廓估算谱形和边跃，近边精细结构需要材料特定的响应。</source>
            <translation>DABAX estimates profiles and edge steps from atomic data. Near-edge fine structure requires a material-specific response.</translation>
        </message>
        <message>
            <source>计算中，请稍后导入。</source>
            <translation>Wait for the calculation before importing.</translation>
        </message>
        <message>
            <source>正在计算预测谱…</source>
            <translation>Calculating spectrum…</translation>
        </message>
        <message>
            <source>拖入两列截面文件，或点击「导入截面」。</source>
            <translation>Drop a two-column cross-section file here or click Import table.</translation>
        </message>
        <message>
            <source>按 Ctrl+Enter 或点击「预测」更新谱图。</source>
            <translation>Press Ctrl+Enter or click Predict to update the plot.</translation>
        </message>
        <message>
            <source>计算中…</source>
            <translation>Calculating…</translation>
        </message>
        <message>
            <source>等待输入或重新计算</source>
            <translation>Ready for input or recalculation</translation>
        </message>
        <message>
            <source>能量损失 (eV)</source>
            <translation>Energy loss (eV)</translation>
        </message>
        <message>
            <source>按所选谱线自动命名</source>
            <translation>Automatic name for selected curve</translation>
        </message>
        <message>
            <source>加入完整谱线 %1，保留所有能量点。</source>
            <translation>Add %1 with all energy points.</translation>
        </message>
        <message>
            <source>请先完成预测。</source>
            <translation>Calculate a spectrum first.</translation>
        </message>
        <message>
            <source>比较与导出 · %1 · %2 个能量点</source>
            <translation>Compare and export · %1 · %2 points</translation>
        </message>
        <message>
            <source>已显示输入截面。填写实验条件后点击「预测」，或取消勾选「计算计数率」使用原截面。</source>
            <translation>Showing input cross section. Enter experimental parameters and click Predict, or clear Calculate count rate to use the input directly.</translation>
        </message>
        <message>
            <source>谱已导出 · %1</source>
            <translation>Exported · %1</translation>
        </message>
        <message>
            <source>项目内的预测截面表无效。</source>
            <translation>The project's cross-section table is invalid.</translation>
        </message>
    </context>
    <context>
        <name>DabaxPrediction</name>
        <message>
            <source>请检查分析器能量、散射角、能损范围、价电子截止能量和偏振分量。</source>
            <translation>Check analyzer energy, scattering angle, energy loss range, valence cutoff and polarization.</translation>
        </message>
        <message>
            <source>DABAX 能损网格需要 2 至 100001 个点。</source>
            <translation>The DABAX energy loss grid needs 2 to 100001 points.</translation>
        </message>
        <message>
            <source>DABAX 截面超出数值范围。</source>
            <translation>The DABAX cross section is outside the numeric range.</translation>
        </message>
    </context>
    <context>
        <name>SpectrumPrediction</name>
        <message>
            <source>第 %1 行需要有限的能量和非负截面两列。</source>
            <translation>Line %1 must contain a finite energy and a nonnegative cross section.</translation>
        </message>
        <message>
            <source>第 %1 行的能量未严格递增。</source>
            <translation>Energy must increase strictly at line %1.</translation>
        </message>
        <message>
            <source>截面文件需要至少两个能量点，且能量跨度必须有限。</source>
            <translation>A cross-section file needs at least two energy points and a finite energy span.</translation>
        </message>
        <message>
            <source>截面谱至少需要两个能量点。</source>
            <translation>The cross section needs at least two energy points.</translation>
        </message>
        <message>
            <source>预测参数必须为非负有限数，且 Δω₂ 必须大于零。</source>
            <translation>Prediction parameters must be finite and nonnegative, with Δω₂ greater than zero.</translation>
        </message>
        <message>
            <source>第 %1 个截面值必须为非负有限数。</source>
            <translation>Cross-section value %1 must be finite and nonnegative.</translation>
        </message>
        <message>
            <source>第 %1 个能量点的预测强度超出数值范围。</source>
            <translation>The predicted intensity at energy point %1 is outside the numeric range.</translation>
        </message>
        <message>
            <source>没有可导出的预测谱。</source>
            <translation>No predicted spectrum is available for export.</translation>
        </message>
    </context>
    <context>
        <name>SpotRoiPlan</name>
        <message>
            <source>%1 的 %2 和 %3 共用像素，请重新匹配。</source>
            <translation>%2 and %3 share pixels on %1. Correct the assignments.</translation>
        </message>
        <message>
            <source>缺少 %1 的探测器尺寸，无法生成双探测器通用 ROI。</source>
            <translation>Missing dimensions for %1. Cannot save a two-detector ROI.</translation>
        </message>
        <message>
            <source>还需确认 %1 个晶体。请匹配光斑或明确标记失效。</source>
            <translation>Pending %1. Assign a spot or mark the crystal invalid.</translation>
        </message>
        <message>
            <source>至少需要一个有效晶体。</source>
            <translation>At least one valid crystal is required.</translation>
        </message>
        <message>
            <source>请选择自动识别生成的光斑结果。</source>
            <translation>Choose a spot detection report.</translation>
        </message>
        <message>
            <source>光斑结果不属于当前扫描。请先打开对应的扫描文件。</source>
            <translation>This report belongs to another scan. Open that scan first.</translation>
        </message>
        <message>
            <source>识别结果的尺寸与 %1 不一致。</source>
            <translation>Detection dimensions do not match %1.</translation>
        </message>
        <message>
            <source>识别结果中的光斑编号、质心或掩膜无效。</source>
            <translation>Invalid spot ID, centroid or mask in the detection report.</translation>
        </message>
        <message>
            <source>光斑 %1 已匹配 %2。请先清除该晶体的匹配。</source>
            <translation>Spot %1 is assigned to %2. Clear that assignment first.</translation>
        </message>
        <message>
            <source>晶体 %1 的设置冲突，未合并。请核对方案或先清除该行。</source>
            <translation>Conflicting assignments for %1. No files merged. Check the files or clear the row first.</translation>
        </message>
        <message>
            <source>晶体 %1 的像素超出当前探测器范围。</source>
            <translation>Pixels for %1 fall outside the detector.</translation>
        </message>
        <message>
            <source>项目中的自动 ROI 草稿与当前扫描不符。</source>
            <translation>The automatic ROI draft does not match the current scan.</translation>
        </message>
        <message>
            <source>项目中的探测器记录重复或无效。</source>
            <translation>Duplicate or invalid detector record in the project.</translation>
        </message>
        <message>
            <source>还需确认 %1。请匹配光斑或明确标记失效。</source>
            <translation>%1 is still pending. Assign a spot or mark it invalid.</translation>
        </message>
    </context>
    <context>
        <name>AirImageView</name>
        <message>
            <source>定位增强 · 仅预览</source>
            <translation>Localization · Preview only</translation>
        </message>
        <message>
            <source>估计本底 · 机器学习</source>
            <translation>Learned background</translation>
        </message>
        <message>
            <source>机器学习的定位增强图仅用于寻找光斑。积分使用带符号的净计数。没有独立空白时，估计本底可能含样品信号。</source>
            <translation>Use the enhanced image only to locate spots. Integrate signed net counts. Without a separate blank, the estimated background may contain sample signal.</translation>
        </message>
        <message>
            <source>逐帧 · 机器学习</source>
            <translation>Per frame · Machine learning</translation>
        </message>
        <message>
            <source>   疑似截顶 %1 帧</source>
            <translation>   Possible clipping in %1 frames</translation>
        </message>
        <message>
            <source>异常像素</source>
            <translation>Invalid pixels</translation>
        </message>
        <message>
            <source>有效</source>
            <translation>Valid</translation>
        </message>
        <message>
            <source>逐帧 · 暗通道</source>
            <translation>Per frame · DCP</translation>
        </message>
        <message>
            <source>逐帧 · 暗通道（低计数）</source>
            <translation>Per frame · DCP (low counts)</translation>
        </message>
        <message>
            <source>先叠加 · 局部平面</source>
            <translation>Sum first · Local plane</translation>
        </message>
        <message>
            <source> · 暗通道全零，未扣除</source>
            <translation> · Zero dark channel, no subtraction</translation>
        </message>
        <message>
            <source>暗通道均为零。原图与净图共用线性色标。增强图仅改变显示，不代表已扣除本底。</source>
            <translation>All dark channels are zero. Raw and net images share a linear scale. Preview enhancement is for display only.</translation>
        </message>
        <message>
            <source>原始求和</source>
            <translation>Raw sum</translation>
        </message>
        <message>
            <source>弥散本底估计</source>
            <translation>Diffuse background estimate</translation>
        </message>
        <message>
            <source>净计数 · 未平滑</source>
            <translation>Net counts · unsmoothed</translation>
        </message>
        <message>
            <source>光斑增强 · 仅预览</source>
            <translation>Enhanced spots · preview only</translation>
        </message>
        <message>
            <source>本底拟合区域</source>
            <translation>Background fit mask</translation>
        </message>
        <message>
            <source>拟合</source>
            <translation>Fit</translation>
        </message>
        <message>
            <source>异常</source>
            <translation>Invalid</translation>
        </message>
        <message>
            <source>保护</source>
            <translation>Guard</translation>
        </message>
        <message>
            <source>x %1   y %2     原始 %3     本底 %4     净计数 %5%6</source>
            <translation>x %1   y %2     Raw %3     Background %4     Net %5%6</translation>
        </message>
        <message>
            <source>   异常像素</source>
            <translation>   Invalid pixel</translation>
        </message>
        <message>
            <source>   保护区域</source>
            <translation>   Protected</translation>
        </message>
        <message>
            <source>去空气散射</source>
            <translation>Remove Air Scattering</translation>
        </message>
        <message>
            <source>探测器全场计数  ·  同列共用色标  ·  左上角为原点，横坐标 x 和纵坐标 y 均为像素编号</source>
            <translation>Full detector counts  ·  Shared scale per column  ·  Pixel coordinates x and y start at the top left</translation>
        </message>
        <message>
            <source>%1    /    帧 %2–%3    /    %4 × %5 px    /    %6 个候选光斑</source>
            <translation>%1    /    Frames %2–%3    /    %4 × %5 px    /    %6 candidate spots</translation>
        </message>
        <message>
            <source>原始与本底采用线性色标。净图保留负值，增强图仅显示高斯平滑后的正值（σ = 1.6 px）。两者均采用 asinh 色标。</source>
            <translation>Raw and background use linear scales. Net counts retain negative values. The preview shows only positive Gaussian-smoothed counts (σ = 1.6 px). Both use asinh scales.</translation>
        </message>
    </context>
    <context>
        <name>AirImageWorkspace</name>
        <message>
            <source>  %1 帧训练像素不足，使用方向插值。</source>
            <translation>  Directional interpolation used for %1 frames with too few training pixels.</translation>
        </message>
        <message>
            <source>定位增强</source>
            <translation>Localization</translation>
        </message>
        <message>
            <source>估计本底</source>
            <translation>Estimated background</translation>
        </message>
        <message>
            <source>定位增强突出紧凑光斑，可能压低弱信号。关闭后查看带符号的积分用净图。</source>
            <translation>Localization emphasizes compact spots and can attenuate weak signals. Turn it off to inspect signed net counts for integration.</translation>
        </message>
        <message>
            <source>局部平面先求和再拟合。暗通道和机器学习逐帧估计并扣除本底，保留负值后叠加。</source>
            <translation>Local plane fits the sum. Dark channel and machine learning estimate the background in each frame and sum the signed differences.</translation>
        </message>
        <message>
            <source>训练扫描…</source>
            <translation>Training scan…</translation>
        </message>
        <message>
            <source>可选。选择相同探测器几何的移动样品网格扫描，从不同样品位置学习固定条纹。</source>
            <translation>Optionally select a moving-sample grid scan with matching geometry to learn stationary streaks across sample positions.</translation>
        </message>
        <message>
            <source>仅用当前扫描</source>
            <translation>Use current scan only</translation>
        </message>
        <message>
            <source>选择移动样品训练扫描</source>
            <translation>Select a moving-sample training scan</translation>
        </message>
        <message>
            <source>扫描文件 (*.nxs *.h5 *.hdf5)</source>
            <translation>Scan files (*.nxs *.h5 *.hdf5)</translation>
        </message>
        <message>
            <source>保护 %1 个局部峰，半径 %2 px。净计数保留负值，估计本底可能包含样品信号。</source>
            <translation>Protected %1 peaks within %2 px. Signed net counts. Background may include sample signal.</translation>
        </message>
        <message>
            <source>  疑似截顶 %1 次，未恢复峰高。</source>
            <translation>  %1 possibly clipped readings. Peak heights remain censored.</translation>
        </message>
        <message>
            <source>  大扫描仅导出求和图、模型和逐帧统计。</source>
            <translation>  Large scan. Export includes sums, model and per-frame statistics only.</translation>
        </message>
        <message>
            <source>当前扫描自监督学习。可选同一几何下的移动样品扫描。</source>
            <translation>Self-supervised on this scan. You can add a moving-sample scan with matching geometry.</translation>
        </message>
        <message>
            <source>  ·  %1 个位置  ·  %2 / %3 帧采用训练扫描</source>
            <translation>  ·  %1 positions  ·  Training scan used in %2 / %3 frames</translation>
        </message>
        <message>
            <source>  ·  无匹配，仅用当前扫描</source>
            <translation>  ·  No match, using current scan only</translation>
        </message>
        <message>
            <source>保护扩展 (px)</source>
            <translation>Extra guard (px)</translation>
        </message>
        <message>
            <source>在 4 像素基础半径上增加保护宽度。亮斑中心及保护区不参与回归。</source>
            <translation>Extend the 4 px base radius. Peak centres and protected regions are excluded from regression.</translation>
        </message>
        <message>
            <source>正在保护 %1 光斑，学习条纹并逐帧扣除…</source>
            <translation>Protecting %1 spots, learning streaks and subtracting per frame…</translation>
        </message>
        <message>
            <source>去空气散射 · %1 · %2 · 帧 %3–%4 · 保护 %5 个峰 · %6 帧采用训练扫描</source>
            <translation>Remove Air Scattering · %1 · %2 · frames %3–%4 · %5 protected peaks · training scan used in %6 frames</translation>
        </message>
        <message>
            <source>本底扣除方法</source>
            <translation>Background method</translation>
        </message>
        <message>
            <source>正在生成叠加图和候选光斑…</source>
            <translation>Preparing the summed image and candidate spots…</translation>
        </message>
        <message>
            <source>红色为叠加图中的异常像素。单帧的零计数参与暗通道计算。</source>
            <translation>Red indicates invalid pixels in the sum. Zero counts in individual frames contribute to the dark channel.</translation>
        </message>
        <message>
            <source>每帧的暗通道均为零，未扣除本底。可切换到「逐帧 · 暗通道（低计数）」。</source>
            <translation>All dark channels are zero. No background was subtracted. Try Per frame · DCP (low counts).</translation>
        </message>
        <message>
            <source>局部平均后每帧的暗通道仍为零，未扣除本底。可试用先叠加再拟合。</source>
            <translation>Dark channels remain zero after averaging. No background was subtracted. Try Sum first · Local plane.</translation>
        </message>
        <message>
            <source>每帧独立扣除后叠加，保留负值。%1 帧暗通道全零，原样累加。弥散本底可能包含样品信号。</source>
            <translation>Summed signed frame residuals. %1 frame(s) with zero dark channel passed through. Diffuse background may include sample signal.</translation>
        </message>
        <message>
            <source>9×9 均值 · 15×15 暗通道 · 偏差校正</source>
            <translation>9×9 mean · 15×15 DCP · Bias correction</translation>
        </message>
        <message>
            <source>15×15 暗通道 · ω = 0.95 · 引导半径 20 px</source>
            <translation>15×15 DCP · ω = 0.95 · Guide radius 20 px</translation>
        </message>
        <message>
            <source>仅对本底估计使用帧内局部均值和分块偏差校正。扣除时使用原始像素。</source>
            <translation>Local means and tile bias correction apply only to the estimate. Subtract it from the original pixels in each frame.</translation>
        </message>
        <message>
            <source>按何恺明等的暗通道先验估计加性分量。只在单独导出的恢复图中除以透射率。</source>
            <translation>Estimate the additive term using the dark channel prior of He et al. Only the separate radiance export uses inverse transmission.</translation>
        </message>
        <message>
            <source>只控制叠加后的候选标记，不改变逐帧本底。</source>
            <translation>Only controls candidate markers on the sum. Per-frame estimates are unchanged.</translation>
        </message>
        <message>
            <source>异常像素</source>
            <translation>Invalid pixels</translation>
        </message>
        <message>
            <source>暗通道全零 · 净计数与原图相同</source>
            <translation>Zero dark channel · Net equals raw</translation>
        </message>
        <message>
            <source>帧 %1–%2。%3 帧暗通道全零，原样累加。</source>
            <translation>Frames %1–%2. %3 frame(s) with zero dark channel passed through unchanged.</translation>
        </message>
        <message>
            <source>正在对 %1 逐帧扣除本底并叠加…</source>
            <translation>Subtracting background per frame and summing %1…</translation>
        </message>
        <message>
            <source>%1 · %2 · %3 · 帧 %4–%5 · %6 帧暗通道全零 · %7 个候选光斑</source>
            <translation>%1 · %2 · %3 · Frames %4–%5 · %6 zero dark channels · %7 candidates</translation>
        </message>
        <message>
            <source>去空气散射</source>
            <translation>Remove Air Scattering</translation>
        </message>
        <message>
            <source>打开扫描</source>
            <translation>Open scans</translation>
        </message>
        <message>
            <source>打开一个或多个 NeXus / HDF5 扫描文件（Ctrl+I）</source>
            <translation>Open one or more NeXus or HDF5 scans (Ctrl+I)</translation>
        </message>
        <message>
            <source>上一个扫描</source>
            <translation>Previous scan</translation>
        </message>
        <message>
            <source>下一个扫描</source>
            <translation>Next scan</translation>
        </message>
        <message>
            <source>扫描文件</source>
            <translation>Scan file</translation>
        </message>
        <message>
            <source>选择扫描</source>
            <translation>Select scan</translation>
        </message>
        <message>
            <source>探测器</source>
            <translation>Detector</translation>
        </message>
        <message>
            <source>导出结果</source>
            <translation>Export</translation>
        </message>
        <message>
            <source>将原图、本底、未平滑净图和掩膜写入 HDF5，同时保存对照图和光斑坐标。</source>
            <translation>Export raw counts, background, unsmoothed net counts and masks to HDF5 with a comparison image and spot coordinates.</translation>
        </message>
        <message>
            <source>全部帧</source>
            <translation>All frames</translation>
        </message>
        <message>
            <source>首帧编号，从 0 开始</source>
            <translation>First frame, starting at 0</translation>
        </message>
        <message>
            <source>末帧编号，包含该帧</source>
            <translation>Last frame, inclusive</translation>
        </message>
        <message>
            <source>末帧</source>
            <translation>End</translation>
        </message>
        <message>
            <source>局部平面拟合窗口的半宽，单位为像素</source>
            <translation>Half-width of the local plane fit window in pixels</translation>
        </message>
        <message>
            <source>半径 (px)</source>
            <translation>Radius (px)</translation>
        </message>
        <message>
            <source>保护 (px)</source>
            <translation>Guard (px)</translation>
        </message>
        <message>
            <source>光斑周围额外排除的像素宽度</source>
            <translation>Additional margin around spots in pixels</translation>
        </message>
        <message>
            <source>光斑阈值</source>
            <translation>Spot threshold</translation>
        </message>
        <message>
            <source>局部对比度阈值，越高越保守。它同时影响光斑保护和候选标记。</source>
            <translation>A higher local contrast threshold is more selective. It affects both masking and spot markers.</translation>
        </message>
        <message>
            <source>局部对比度阈值</source>
            <translation>Local contrast threshold</translation>
        </message>
        <message>
            <source>估计并扣除</source>
            <translation>Subtract</translation>
        </message>
        <message>
            <source>取消</source>
            <translation>Cancel</translation>
        </message>
        <message>
            <source>显示内容</source>
            <translation>Display mode</translation>
        </message>
        <message>
            <source>三图对照</source>
            <translation>Comparison</translation>
        </message>
        <message>
            <source>原始求和</source>
            <translation>Raw sum</translation>
        </message>
        <message>
            <source>弥散本底</source>
            <translation>Background</translation>
        </message>
        <message>
            <source>净计数</source>
            <translation>Net counts</translation>
        </message>
        <message>
            <source>光斑增强</source>
            <translation>Enhanced spots</translation>
        </message>
        <message>
            <source>拟合区域</source>
            <translation>Fit mask</translation>
        </message>
        <message>
            <source>增强预览</source>
            <translation>Enhance preview</translation>
        </message>
        <message>
            <source>切换第三幅图。关闭增强后显示带负值的原始净计数。</source>
            <translation>Switch the third image. Turn enhancement off for unsmoothed signed net counts.</translation>
        </message>
        <message>
            <source>标出候选</source>
            <translation>Mark spots</translation>
        </message>
        <message>
            <source>编号对应当前扫描的 candidates.csv 排名，仅标示候选光斑，不更改 ROI。</source>
            <translation>Numbers match the ranks in candidates.csv for this scan. Markers do not change ROIs.</translation>
        </message>
        <message>
            <source>滚轮缩放 · 拖动平移 · 双击复位    增强仅供预览，净计数保留负值。弥散本底可能包含样品信号。</source>
            <translation>Wheel to zoom · Drag to pan · Double-click to reset    Net counts retain negatives. Background may include sample signal.</translation>
        </message>
        <message>
            <source>恢复全图（双击）</source>
            <translation>Reset zoom (double-click)</translation>
        </message>
        <message>
            <source>直接读取探测器图像。可在每帧内扣除后叠加，也可先叠加再拟合。无需 ROI、弹性标定或 I0。</source>
            <translation>Work from detector images. Subtract per frame and sum, or fit the sum. No ROI, elastic calibration or I0 needed.</translation>
        </message>
        <message>
            <source>正在保护光斑并拟合二维本底…</source>
            <translation>Protecting spots and fitting the background…</translation>
        </message>
        <message>
            <source>打开扫描文件，查看全场光斑</source>
            <translation>Open a scan to view spots across the detector</translation>
        </message>
        <message>
            <source>估计的是图像中缓慢变化的弥散本底，不能单独确定空气散射的贡献。</source>
            <translation>The image estimates the smooth diffuse background. It cannot isolate the contribution from air.</translation>
        </message>
        <message>
            <source>蓝色参与拟合，橙色保护光斑，红色标示异常像素。</source>
            <translation>Fit pixels are blue, protected spots orange and invalid pixels red.</translation>
        </message>
        <message>
            <source>滚轮缩放 · 拖动平移 · 双击复位    原图与本底采用线性色标，净图采用 asinh 色标，灰点为异常像素。</source>
            <translation>Wheel to zoom · Drag to pan · Double-click to reset    Raw and background are linear. Net uses asinh. Gray marks invalid pixels.</translation>
        </message>
        <message>
            <source>%1 × %2  ·  %3 帧  ·  %4 个候选光斑  ·  %5 个异常像素</source>
            <translation>%1 × %2  ·  %3 frames  ·  %4 spots  ·  %5 invalid pixels</translation>
        </message>
        <message>
            <source>  ·  %1 处扩大窗口</source>
            <translation>  ·  %1 enlarged windows</translation>
        </message>
        <message>
            <source>帧 %1–%2。拟合时共排除 %3 个像素。</source>
            <translation>Frames %1–%2. The fit excludes %3 pixels.</translation>
        </message>
        <message>
            <source>参数已更改，点击「估计并扣除」重新计算。</source>
            <translation>Settings changed. Click Subtract to recalculate.</translation>
        </message>
        <message>
            <source>找不到扫描文件，请重新打开。
%1</source>
            <translation>Scan unavailable. Open the file again.
%1</translation>
        </message>
        <message>
            <source>首帧不能大于末帧。</source>
            <translation>The first frame cannot exceed the last frame.</translation>
        </message>
        <message>
            <source>正在读取并累加 %1 探测器帧…</source>
            <translation>Reading and summing %1 detector frames…</translation>
        </message>
        <message>
            <source>正在取消…</source>
            <translation>Canceling…</translation>
        </message>
        <message>
            <source>已取消。点击「估计并扣除」可重试。</source>
            <translation>Canceled. Click Subtract to retry.</translation>
        </message>
        <message>
            <source>无法处理 %1，请检查探测器和帧范围。
%2</source>
            <translation>Could not process %1. Check the detector and frame range.
%2</translation>
        </message>
        <message>
            <source>全场本底 · %1 · %2 · 帧 %3–%4 · 半径 %5 px · 保护 %6 px · 阈值 %7 · %8 个候选光斑</source>
            <translation>Full-field background · %1 · %2 · Frames %3–%4 · Radius %5 px · Guard %6 px · Threshold %7 · %8 candidates</translation>
        </message>
        <message>
            <source>选择全场图像结果的保存位置</source>
            <translation>Choose a folder for full-field results</translation>
        </message>
        <message>
            <source>已导出到 %1</source>
            <translation>Exported to %1</translation>
        </message>
    </context>
    <context>
        <name>RunDirectory</name>
        <message>
            <source>未登记的产物 %1，请在 ArtifactCatalog 登记。</source>
            <translation>Unregistered artifact %1. Add it to ArtifactCatalog.</translation>
        </message>
    </context>
    <context>
        <name>PlotUi</name>
        <message><source>保存图片</source><translation>Save Image</translation></message>
        <message><source>PNG 图像 (*.png)</source><translation>PNG image (*.png)</translation></message>
        <message><source>图片文件名须以 .png 结尾。</source><translation>The image filename must end in .png.</translation></message>
        <message><source>无法保存图片到 %1。</source><translation>Could not save the image to %1.</translation></message>
    </context>
    <context>
        <name>RoiReference</name>
        <message>
            <source>参考 ROI 文件过大。</source>
            <translation>The reference ROI file is too large.</translation>
        </message>
        <message>
            <source>参考 ROI 与 %1 的尺寸不符。</source>
            <translation>Reference ROI dimensions do not match %1.</translation>
        </message>
        <message>
            <source>当前探测器没有可用的参考位置。</source>
            <translation>No reference positions are available for this detector.</translation>
        </message>
        <message>
            <source>无参考位置</source>
            <translation>No reference</translation>
        </message>
        <message>
            <source>附近无可靠光斑</source>
            <translation>No reliable spot nearby</translation>
        </message>
        <message>
            <source>位置有歧义</source>
            <translation>Ambiguous</translation>
        </message>
        <message>
            <source>超出探测器</source>
            <translation>Outside detector</translation>
        </message>
        <message>
            <source>质心与掩膜不符</source>
            <translation>Centroid outside mask bounds</translation>
        </message>
        <message>
            <source>边缘已裁切</source>
            <translation>Clipped at edge</translation>
        </message>
        <message>
            <source>与 %1 共用像素</source>
            <translation>Shares pixels with %1</translation>
        </message>
    </context>
    <context>
        <name>RoiReferenceDialog</name>
        <message>
            <source>按参考位置粗配对</source>
            <translation>Match Spots by Reference</translation>
        </message>
        <message>
            <source>寻找临近光斑</source>
            <translation>Find Nearby Spots</translation>
        </message>
        <message>
            <source>全部识别结果</source>
            <translation>All detections</translation>
        </message>
        <message>
            <source>全部晶体</source>
            <translation>All crystals</translation>
        </message>
        <message>
            <source>仅所选晶体</source>
            <translation>Selected crystals only</translation>
        </message>
        <message>
            <source>匹配半径</source>
            <translation>Radius</translation>
        </message>
        <message>
            <source>估计模组平移</source>
            <translation>Estimate module shift</translation>
        </message>
        <message>
            <source>至少 4 对位置一致才估计模组平移。匹配半径限制平移后的残差。</source>
            <translation>Estimate a shift from at least four consistent pairs. The radius limits the residual after shifting.</translation>
        </message>
        <message>
            <source>放大所选</source>
            <translation>Zoom to selection</translation>
        </message>
        <message>
            <source>虚线为参考位置，绿色为勾选的掩膜。点击表格核对每个晶体。</source>
            <translation>Dashed boxes show references. Green masks are checked. Select a row to inspect a crystal.</translation>
        </message>
        <message>
            <source>虚线为原位置，绿色为勾选的建议。已有 ROI 优先于参考位置。</source>
            <translation>Dashed boxes show starting positions. Green boxes are checked. Existing ROIs take precedence.</translation>
        </message>
        <message>
            <source>采用</source>
            <translation>Use</translation>
        </message>
        <message>
            <source>晶体</source>
            <translation>Crystal</translation>
        </message>
        <message>
            <source>光斑</source>
            <translation>Spot</translation>
        </message>
        <message>
            <source>质心 X, Y</source>
            <translation>Centre X, Y</translation>
        </message>
        <message>
            <source>残差 / px</source>
            <translation>Residual / px</translation>
        </message>
        <message>
            <source>状态</source>
            <translation>Status</translation>
        </message>
        <message>
            <source>勾选建议</source>
            <translation>Check Suggested</translation>
        </message>
        <message>
            <source>全部取消勾选</source>
            <translation>Uncheck All</translation>
        </message>
        <message>
            <source>应用勾选</source>
            <translation>Apply Checked</translation>
        </message>
        <message>
            <source>取消</source>
            <translation>Cancel</translation>
        </message>
        <message>
            <source>已勾选 %1 / %2 个晶体。未勾选的行保持原样。</source>
            <translation>%1 of %2 crystals checked. Unchecked rows stay unchanged.</translation>
        </message>
        <message>
            <source>建议采用</source>
            <translation>Suggested</translation>
        </message>
        <message>
            <source>没有待处理的晶体。</source>
            <translation>No crystals to process.</translation>
        </message>
        <message>
            <source>%1 · %2 · 模组平移 (%3) px</source>
            <translation>%1 · %2 · Shift (%3) px</translation>
        </message>
    </context>
    <context>
        <name>RoiReferencePicker</name>
        <message>
            <source>参考位置</source>
            <translation>Reference</translation>
        </message>
        <message>
            <source>关闭</source>
            <translation>Off</translation>
        </message>
        <message>
            <source>请选择参考 ROI</source>
            <translation>Choose a reference</translation>
        </message>
        <message>
            <source>内置 · 2026-12-28</source>
            <translation>Built-in · 2026-12-28</translation>
        </message>
        <message>
            <source>载入参考…</source>
            <translation>Load Reference…</translation>
        </message>
        <message>
            <source>只读取有效晶体的位置和形状，不改变已有 ROI。</source>
            <translation>Load the positions and shapes of valid crystals. Existing ROIs stay unchanged.</translation>
        </message>
        <message>
            <source>选择参考 ROI</source>
            <translation>Select Reference ROIs</translation>
        </message>
        <message>
            <source>XRI ROI (*.roi.json *.json)</source>
            <translation>XRI ROI (*.roi.json *.json)</translation>
        </message>
    </context>
    <context>
        <name>QMerge</name>
        <message>
            <source>%1 · %2 缺少有效的分析器能量或散射角，请改用平均 q 或载入带几何的谱。</source>
            <translation>%1 · %2 lacks a valid analyzer energy or scattering angle. Use mean q or load spectra with geometry.</translation>
        </message>
        <message>
            <source>请检查 q 范围、箱宽、能量步长和补点上限。</source>
            <translation>Check the q range, bin width, energy step and gap limit.</translation>
        </message>
        <message>
            <source>同一份结果只能使用一次。请移除重复的文件或目录。</source>
            <translation>Remove repeated files or folders. Each result can be included only once.</translation>
        </message>
        <message>
            <source>%1 的能量轴或倍率无效。</source>
            <translation>Invalid energy axis or scale for %1.</translation>
        </message>
        <message>
            <source>%1 的能量轴必须严格递增。</source>
            <translation>The energy axis for %1 must be strictly increasing.</translation>
        </message>
        <message>
            <source>%1 · %2 的 q 无效。</source>
            <translation>Invalid q for %1 · %2.</translation>
        </message>
        <message>
            <source>样品名称不同（%1、%2），请只勾选同一样品的谱。</source>
            <translation>Different samples (%1, %2). Select spectra from the same sample.</translation>
        </message>
        <message>
            <source>部分文件无样品名，请核对样品和吸收边。</source>
            <translation>Some files lack a sample name. Check the sample and absorption edge.</translation>
        </message>
        <message>
            <source>吸收边不同（%1、%2），请分开处理。</source>
            <translation>Different edges (%1, %2). Process them separately.</translation>
        </message>
        <message>
            <source>强度单位或 I₀ 归一化不一致（%1、%2），请分开处理。</source>
            <translation>Intensity units or I₀ normalization differ (%1, %2). Process them separately.</translation>
        </message>
        <message>
            <source>部分文件未注明强度单位，请核对 I₀ 和强度标度。</source>
            <translation>Some files lack intensity units. Check I₀ normalization and the intensity scale.</translation>
        </message>
        <message>
            <source>%1 未记录可靠的累加扫描数。请关闭按扫描数折算，核对后手动调整倍率。</source>
            <translation>%1 lacks a reliable count of summed scans. Disable division by scan count and check the scale manually.</translation>
        </message>
        <message>
            <source>所选范围内没有可用晶体。请检查 q 表、勾选项和分箱范围。</source>
            <translation>No usable crystals in range. Check the q table, selection and bin limits.</translation>
        </message>
        <message>
            <source>同时选中了原始谱和扣背景谱。请统一选择输入强度，或只勾选一种结果。</source>
            <translation>Raw and background-subtracted results are both selected. Choose input intensity for all or select just one result type.</translation>
        </message>
        <message>
            <source>部分文件没有扣背景列，请选择输入强度或取消勾选这些文件。</source>
            <translation>Some files lack background-subtracted data. Choose input intensity or deselect those files.</translation>
        </message>
        <message>
            <source>各状态的累加扫描数不同或未知，请核对倍率。</source>
            <translation>Scan counts differ or are unknown. Check the scale factors.</translation>
        </message>
        <message>
            <source>已跳过 %1 条未勾选或缺少有效几何的谱。</source>
            <translation>Skipped %1 spectra that were deselected or lacked valid geometry.</translation>
        </message>
        <message>
            <source>所选状态没有共同能损范围，请核对能量零点和吸收边。</source>
            <translation>No shared energy range. Check the energy zero and absorption edge.</translation>
        </message>
        <message>
            <source>能量网格过密，请增大步长。</source>
            <translation>Energy grid too dense. Increase the step.</translation>
        </message>
        <message>
            <source>共同能区内不足两个能量点，请检查能区或减小能量步长。</source>
            <translation>Fewer than two points in the common energy range. Check the range or reduce the step.</translation>
        </message>
        <message>
            <source>分箱过多。请减少 q 范围或增大步长（最多 4096 箱、500 万个网格点）。</source>
            <translation>Reduce the q range or increase the step. The limit is 4096 bins and 5 million grid points.</translation>
        </message>
        <message>
            <source>强度或离散度超出数值范围，请检查倍率。</source>
            <translation>Intensity or standard deviation overflow. Check the scales.</translation>
        </message>
        <message>
            <source>%1 · %2 缺少所选强度列或数据长度错误。</source>
            <translation>%1 · %2 lacks the selected signal or has an incorrect data length.</translation>
        </message>
        <message>
            <source>分状态预览过大，请增大分箱宽度或能量步长。</source>
            <translation>The per-setting preview is too large. Increase the bin width or energy step.</translation>
        </message>
        <message>
            <source>强度超出数值范围，请检查倍率。</source>
            <translation>Intensity overflow. Check the scales.</translation>
        </message>
        <message>
            <source>当前能区和 q 范围内没有有效强度。</source>
            <translation>No valid intensity in the current energy and q range.</translation>
        </message>
        <message>
            <source>q 表须有 crystal 和 q_ave_A^-1（或 q_ave）列，使用制表符分隔。</source>
            <translation>The tab-delimited q table requires crystal and q_ave_A^-1 (or q_ave) columns.</translation>
        </message>
        <message>
            <source>q 表重复</source>
            <translation>Duplicate in q table</translation>
        </message>
        <message>
            <source>q 表未启用</source>
            <translation>Disabled in q table</translation>
        </message>
        <message>
            <source>无有效 q</source>
            <translation>Invalid q</translation>
        </message>
        <message>
            <source>无法解析同目录的 spectrum_info.json。</source>
            <translation>Cannot parse spectrum_info.json in this folder.</translation>
        </message>
        <message>
            <source>谱文件与同目录的 I₀ 归一化记录不一致。</source>
            <translation>I₀ normalization differs between the spectrum and its metadata.</translation>
        </message>
        <message>
            <source>%1 在谱文件和 q 表中的 q 不一致，请检查角度设置。</source>
            <translation>q for %1 differs between the file and q table. Check the angle settings.</translation>
        </message>
        <message>
            <source>q 表缺少此晶体</source>
            <translation>Missing from q table</translation>
        </message>
        <message>
            <source>找不到逐晶体谱，请选择含 spectra.h5 或 spectrum_all_data.txt 的结果目录。</source>
            <translation>Select a result folder containing spectra.h5 or spectrum_all_data.txt.</translation>
        </message>
        <message>
            <source>近边表缺少逐晶体 _input 列，请使用第 8 步的完整导出。</source>
            <translation>Missing per-crystal _input columns. Use a full step 8 export.</translation>
        </message>
        <message>
            <source>请选择 XRI 的逐晶体 HDF5 或制表符文本。</source>
            <translation>Select an XRI per-crystal HDF5 or tab-delimited file.</translation>
        </message>
        <message>
            <source>缺少逐晶体谱矩阵，请先在谱学第 5 或第 8 步导出。</source>
            <translation>Missing per-crystal spectra. Export them in spectroscopy step 5 or 8.</translation>
        </message>
        <message>
            <source>输入强度和扣背景谱的晶体或能量轴不一致。</source>
            <translation>Input and background-subtracted signals have different crystal labels or energy axes.</translation>
        </message>
        <message>
            <source>请确认关联的 q 表来自该谱的同一角度设置。</source>
            <translation>Check that the linked q table comes from the same angle setting.</translation>
        </message>
        <message>
            <source>没有可用的逐晶体 q。请关联同状态的 spectrum_rois.txt，或导入带 q 的逐晶体 HDF5。</source>
            <translation>No usable per-crystal q. Link spectrum_rois.txt for this setting or load a per-crystal HDF5 file with q.</translation>
        </message>
        <message>
            <source>没有可导出的合并结果。</source>
            <translation>No merged results to export.</translation>
        </message>
        <message>
            <source>关联的 q 表与谱文件记录的样品或吸收边不符。</source>
            <translation>The linked q table and spectrum refer to different samples or absorption edges.</translation>
        </message>
        <message>
            <source>S%1 和 S%2 引用了同一扫描，请检查是否重复计入。</source>
            <translation>S%1 and S%2 refer to the same scan. Check for double counting.</translation>
        </message>
    </context>
    <context>
        <name>QMergeView</name>
        <message>
            <source>各谱仪状态的 q 覆盖</source>
            <translation>q coverage by setting</translation>
        </message>
        <message>
            <source>q 与能量转移矩阵</source>
            <translation>q and energy loss</translation>
        </message>
        <message>
            <source>单晶体</source>
            <translation>Single</translation>
        </message>
        <message>
            <source>同状态重叠</source>
            <translation>Within setting</translation>
        </message>
        <message>
            <source>跨状态重叠</source>
            <translation>Across settings</translation>
        </message>
        <message>
            <source>仅估算</source>
            <translation>Estimated</translation>
        </message>
        <message>
            <source>缺测</source>
            <translation>Missing</translation>
        </message>
        <message>
            <source>能损 (eV)</source>
            <translation>Energy loss (eV)</translation>
        </message>
        <message>
            <source>q %1–%2 Å⁻¹ · %3 条晶体谱 · %4 个状态</source>
            <translation>q %1–%2 Å⁻¹ · %3 spectra · %4 settings</translation>
        </message>
        <message>
            <source>实测 %1 · 有效 q %2 · %3 条谱</source>
            <translation>Measured %1 · effective q %2 · %3 spectra</translation>
        </message>
        <message>
            <source>估算 %1</source>
            <translation>Estimated %1</translation>
        </message>
        <message>
            <source>
S%1 · %2 条谱</source>
            <translation>
S%1 · %2 spectra</translation>
        </message>
        <message>
            <source>色带</source>
            <translation>Strip</translation>
        </message>
        <message>
            <source>柱形</source>
            <translation>Bars</translation>
        </message>
        <message>
            <source>晶体谱数</source>
            <translation>Spectra</translation>
        </message>
    </context>
    <context>
        <name>QMergePage</name>
        <message>
            <source>多角度 q 合并</source>
            <translation>Multi-angle q Merge</translation>
        </message>
        <message>
            <source>添加谱文件…</source>
            <translation>Add spectra…</translation>
        </message>
        <message>
            <source>多选逐晶体 HDF5 或文本，也可拖入多个结果目录。</source>
            <translation>Select per-crystal HDF5 or text files, or drop multiple result folders.</translation>
        </message>
        <message>
            <source>添加目录…</source>
            <translation>Add folder…</translation>
        </message>
        <message>
            <source>项目结果</source>
            <translation>Project results</translation>
        </message>
        <message>
            <source>从当前样品已导出的谱学结果中选择。</source>
            <translation>Choose from spectroscopy results exported for this sample.</translation>
        </message>
        <message>
            <source>重新载入</source>
            <translation>Reload</translation>
        </message>
        <message>
            <source>加入数据比较</source>
            <translation>Add to comparison</translation>
        </message>
        <message>
            <source>导出结果</source>
            <translation>Export results</translation>
        </message>
        <message>
            <source>取消</source>
            <translation>Cancel</translation>
        </message>
        <message>
            <source>选择谱学结果目录</source>
            <translation>Choose a spectroscopy result folder</translation>
        </message>
        <message>
            <source>无法打开目录 %1</source>
            <translation>Cannot open folder %1</translation>
        </message>
        <message>
            <source>谱仪状态</source>
            <translation>Spectrometer settings</translation>
        </message>
        <message>
            <source>状态 / 文件</source>
            <translation>Setting / file</translation>
        </message>
        <message>
            <source>晶体</source>
            <translation>Crystals</translation>
        </message>
        <message>
            <source>倍率</source>
            <translation>Scale</translation>
        </message>
        <message>
            <source>合并前对该状态的每条谱乘以此倍率。</source>
            <translation>Multiply every spectrum in this setting by this factor before merging.</translation>
        </message>
        <message>
            <source>关联 q 表…</source>
            <translation>Link q table…</translation>
        </message>
        <message>
            <source>为所选谱关联同角度的 spectrum_rois.txt。</source>
            <translation>Link spectrum_rois.txt from the same angle as the selected spectra.</translation>
        </message>
        <message>
            <source>移除</source>
            <translation>Remove</translation>
        </message>
        <message>
            <source>q 分箱 (Å⁻¹)</source>
            <translation>q bins (Å⁻¹)</translation>
        </message>
        <message>
            <source>晶体平均 q</source>
            <translation>Mean q per crystal</translation>
        </message>
        <message>
            <source>逐能量点 q(E)</source>
            <translation>q(E) at each energy</translation>
        </message>
        <message>
            <source>逐点模式按各晶体的分析器能量和散射角计算，适合宽能区。</source>
            <translation>Use analyzer energy and scattering angle for each crystal. Useful for wide energy ranges.</translation>
        </message>
        <message>
            <source>分配依据</source>
            <translation>Assign by</translation>
        </message>
        <message>
            <source>箱宽</source>
            <translation>Bin width</translation>
        </message>
        <message>
            <source>自动覆盖所选晶体</source>
            <translation>Cover selected crystals</translation>
        </message>
        <message>
            <source>q 下限</source>
            <translation>q min</translation>
        </message>
        <message>
            <source>q 上限</source>
            <translation>q max</translation>
        </message>
        <message>
            <source>范围</source>
            <translation>Range</translation>
        </message>
        <message>
            <source>线性估算短缺口</source>
            <translation>Fill short gaps</translation>
        </message>
        <message>
            <source>只在两侧有实测值且中间没有晶体的能量点插值。估算谱单列保存。</source>
            <translation>Interpolate only across empty bins with measurements on both sides. Estimates are saved separately.</translation>
        </message>
        <message>
            <source>最多 </source>
            <translation>Up to </translation>
        </message>
        <message>
            <source> 箱</source>
            <translation> bin(s)</translation>
        </message>
        <message>
            <source>强度与能损</source>
            <translation>Intensity and energy loss</translation>
        </message>
        <message>
            <source>自动 · 优先扣背景</source>
            <translation>Auto · prefer corrected</translation>
        </message>
        <message>
            <source>输入强度</source>
            <translation>Input intensity</translation>
        </message>
        <message>
            <source>扣背景强度</source>
            <translation>Background-subtracted</translation>
        </message>
        <message>
            <source>信号</source>
            <translation>Signal</translation>
        </message>
        <message>
            <source>各状态等权</source>
            <translation>Equal settings</translation>
        </message>
        <message>
            <source>各晶体等权</source>
            <translation>Equal crystals</translation>
        </message>
        <message>
            <source>各状态等权时，先对同一状态内的晶体取平均，再对状态取平均。</source>
            <translation>Average crystals within each setting first, then average the setting means.</translation>
        </message>
        <message>
            <source>重叠区</source>
            <translation>Overlap</translation>
        </message>
        <message>
            <source>除以各状态的累加扫描数</source>
            <translation>Divide by summed scan count</translation>
        </message>
        <message>
            <source>仅适用于有明确扫描累加记录的结果，额外倍率仍然生效。</source>
            <translation>Applies only to documented sums. Scale factors still apply.</translation>
        </message>
        <message>
            <source>自动 · 较粗的原网格</source>
            <translation>Auto · coarsest axis</translation>
        </message>
        <message>
            <source>只使用共同能损范围。设为 0 保留采样较粗的原网格。</source>
            <translation>Use the shared energy range. Set to 0 to keep the coarsest input grid.</translation>
        </message>
        <message>
            <source>能损步长</source>
            <translation>Step (eV)</translation>
        </message>
        <message>
            <source>把同一样品、同一吸收边的多个谱学结果拖到这里，或点「添加谱文件」。</source>
            <translation>Drop results from the same sample and edge here, or choose Add spectra.</translation>
        </message>
        <message>
            <source>第 5 步　选择各角度的结果目录、spectra.h5 或 spectrum_all_data.txt。</source>
            <translation>Step 5   Select each result folder, spectra.h5 or spectrum_all_data.txt.</translation>
        </message>
        <message>
            <source>第 8 步　选择逐晶体 HDF5。使用文本时，请为每组关联对应的 spectrum_rois.txt。</source>
            <translation>Step 8   Select per-crystal HDF5 files. For text files, link each setting to its own spectrum_rois.txt.</translation>
        </message>
        <message>
            <source>可先用一组数据检查覆盖。不同状态下的同名晶体分别计入，缺测区默认留空。</source>
            <translation>Start with one file to inspect coverage. Matching crystal names in different settings count separately. Empty bins stay empty by default.</translation>
        </message>
        <message>
            <source>箱心 q</source>
            <translation>Bin q</translation>
        </message>
        <message>
            <source>有效 q</source>
            <translation>Eff. q</translation>
        </message>
        <message>
            <source>状态</source>
            <translation>Sets</translation>
        </message>
        <message>
            <source>覆盖</source>
            <translation>Status</translation>
        </message>
        <message>
            <source>该箱各实测能量点的有效 q 均值 (Å⁻¹)。</source>
            <translation>Mean effective q across measured energy points (Å⁻¹).</translation>
        </message>
        <message>
            <source>至少贡献过一个有效点的晶体谱条数。</source>
            <translation>Number of spectra with at least one valid point.</translation>
        </message>
        <message>
            <source>各状态均值</source>
            <translation>Setting means</translation>
        </message>
        <message>
            <source>分箱谱</source>
            <translation>Spectra</translation>
        </message>
        <message>
            <source>实测强度</source>
            <translation>Measured intensity</translation>
        </message>
        <message>
            <source>逐点覆盖</source>
            <translation>Coverage</translation>
        </message>
        <message>
            <source>悬停查看逐点读数，单击回到对应分箱。实测强度图不含估算值。</source>
            <translation>Hover for values and click to select a bin. The intensity map excludes estimates.</translation>
        </message>
        <message>
            <source>q–能损图</source>
            <translation>q–energy map</translation>
        </message>
        <message>
            <source>勾选参与合并的晶体。Δq 为几何宽度，不用作误差权重。</source>
            <translation>Select crystals to include. Δq is a geometric width and does not weight intensities.</translation>
        </message>
        <message>
            <source>启用所选</source>
            <translation>Include selected</translation>
        </message>
        <message>
            <source>排除所选</source>
            <translation>Exclude selected</translation>
        </message>
        <message>
            <source>平均 q (Å⁻¹)</source>
            <translation>Mean q (Å⁻¹)</translation>
        </message>
        <message>
            <source>分析器 (keV)</source>
            <translation>Analyzer (keV)</translation>
        </message>
        <message>
            <source>备注</source>
            <translation>Notes</translation>
        </message>
        <message>
            <source>逐晶体</source>
            <translation>Crystals</translation>
        </message>
        <message>
            <source>选择一个或多个谱仪状态的逐晶体谱</source>
            <translation>Choose per-crystal spectra for one or more settings</translation>
        </message>
        <message>
            <source>逐晶体谱 (*.h5 *.hdf5 *.nxs *.txt *.tsv)</source>
            <translation>Per-crystal spectra (*.h5 *.hdf5 *.nxs *.txt *.tsv)</translation>
        </message>
        <message>
            <source>关联所选状态的逐晶体 q 表</source>
            <translation>Link a per-crystal q table for the selected setting</translation>
        </message>
        <message>
            <source>逐晶体 q 表 (*.txt *.tsv)</source>
            <translation>Per-crystal q table (*.txt *.tsv)</translation>
        </message>
        <message>
            <source>选择 q 合并结果的上级目录</source>
            <translation>Choose the parent folder for q merge results</translation>
        </message>
        <message>
            <source>原始谱</source>
            <translation>Raw spectra</translation>
        </message>
        <message>
            <source>近边 HDF5</source>
            <translation>Near-edge HDF5</translation>
        </message>
        <message>
            <source>近边文本</source>
            <translation>Near-edge text</translation>
        </message>
        <message>
            <source>跳过 %1 份重复结果。</source>
            <translation>Skipped %1 duplicate results.</translation>
        </message>
        <message>
            <source>正在读取逐晶体谱并计算 q 分布…</source>
            <translation>Reading per-crystal spectra and computing q coverage…</translation>
        </message>
        <message>
            <source>总谱点数过多。请移除部分文件，或先裁剪到目标能区。</source>
            <translation>Too many spectral points. Remove files or crop the energy range first.</translation>
        </message>
        <message>
            <source>正在导出 q 合并结果…</source>
            <translation>Exporting merged spectra…</translation>
        </message>
        <message>
            <source>已导出至 %1</source>
            <translation>Exported to %1</translation>
        </message>
        <message>
            <source>已取消。可点「重新载入」再次计算。</source>
            <translation>Canceled. Click Reload to compute again.</translation>
        </message>
        <message>
            <source>%1 的强度倍率</source>
            <translation>Intensity scale for %1</translation>
        </message>
        <message>
            <source>按角度添加谱。勾选参与合并的状态。</source>
            <translation>Add spectra by angle. Check the settings to include.</translation>
        </message>
        <message>
            <source>%1–%2 eV</source>
            <translation>%1–%2 eV</translation>
        </message>
        <message>
            <source>累加 %1 扫</source>
            <translation>Scans summed %1</translation>
        </message>
        <message>
            <source>累加数未知</source>
            <translation>Unknown scan count</translation>
        </message>
        <message>
            <source>单位未知</source>
            <translation>Unknown units</translation>
        </message>
        <message>
            <source>状态未启用</source>
            <translation>Setting disabled</translation>
        </message>
        <message>
            <source>请检查输入文件和分箱设置</source>
            <translation>Check input files and bin settings</translation>
        </message>
        <message>
            <source>可拖入多个谱文件或结果目录  ·  Ctrl+I 添加谱文件  ·  F1 查看说明</source>
            <translation>Drop files or result folders  ·  Ctrl+I to add spectra  ·  F1 for help</translation>
        </message>
        <message>
            <source>柱高为该箱贡献过数据的晶体谱条数，颜色对应左侧状态。下方色带按逐点覆盖标识。</source>
            <translation>Bar height counts contributing crystal spectra. Colors match the settings on the left. The strip below shows coverage.</translation>
        </message>
        <message>
            <source>q %1–%2 Å⁻¹
实测 %3 / %4 点 · 跨状态重叠 %5 点 · 估算 %6 点</source>
            <translation>q %1–%2 Å⁻¹
Measured %3 / %4 · Overlap across settings %5 · Estimated %6</translation>
        </message>
        <message>
            <source>跨状态</source>
            <translation>Across</translation>
        </message>
        <message>
            <source>重叠</source>
            <translation>Overlap</translation>
        </message>
        <message>
            <source>实测</source>
            <translation>Measured</translation>
        </message>
        <message>
            <source>估算</source>
            <translation>Estimate</translation>
        </message>
        <message>
            <source>缺测</source>
            <translation>Missing</translation>
        </message>
        <message>
            <source>%1  ·  能损 %2–%3 eV，共 %4 点</source>
            <translation>%1  ·  Energy loss %2–%3 eV, %4 points</translation>
        </message>
        <message>
            <source>%1 条晶体谱在范围外。</source>
            <translation>%1 crystal spectra outside the q range.</translation>
        </message>
        <message>
            <source>  ·  点击柱形或表格可查看对应谱线。</source>
            <translation>  ·  Click a bar or table row to view the spectrum.</translation>
        </message>
        <message>
            <source>没有可显示的分箱谱。请检查下方提示或切到「逐晶体」核对选择。</source>
            <translation>No spectra to display. Check the message below or review the crystal selection.</translation>
        </message>
        <message>
            <source>实测 %1/%2 点 · 估算 %3 点</source>
            <translation>Measured %1/%2 · Estimated %3</translation>
        </message>
        <message>
            <source>此箱没有有效测量。
可调整箱宽或补测该 q 区间。</source>
            <translation>No valid measurements in this bin.
Adjust the bin width or measure this q interval.</translation>
        </message>
        <message>
            <source>合并谱</source>
            <translation>Merged</translation>
        </message>
        <message>
            <source>估算谱</source>
            <translation>Estimated</translation>
        </message>
        <message>
            <source>有效 q 均值 %1 Å⁻¹</source>
            <translation>Mean effective q %1 Å⁻¹</translation>
        </message>
        <message>
            <source>仅插值 · 箱心 q %1 Å⁻¹</source>
            <translation>Interpolated only · bin center %1 Å⁻¹</translation>
        </message>
        <message>
            <source>将当前实测合并谱加入数据比较。</source>
            <translation>Add the current measured spectrum to Data Comparison.</translation>
        </message>
        <message>
            <source>仅完整实测谱可加入比较，含缺点的谱请导出查看。</source>
            <translation>Only fully measured spectra can be compared. Export partial spectra for inspection.</translation>
        </message>
        <message>
            <source>合并谱 · q %1 Å⁻¹</source>
            <translation>Merged · q %1 Å⁻¹</translation>
        </message>
        <message>
            <source>多角度 q 合并 · 箱 %1–%2 Å⁻¹ · %3 条晶体谱 · %4</source>
            <translation>Multi-angle q Merge · bin %1–%2 Å⁻¹ · %3 spectra · %4</translation>
        </message>
        <message>
            <source>上次导出目录</source>
            <translation>Last export</translation>
        </message>
        <message>
            <source>优化箱界</source>
            <translation>Shift edges</translation>
        </message>
        <message>
            <source>自动范围、晶体平均 q 模式下，保持箱宽不变，平移箱界使它尽量远离测得的 q。</source>
            <translation>With automatic range and mean q, shift the grid to keep bin edges as far from measured q values as possible at the chosen width.</translation>
        </message>
        <message>
            <source>%1 条晶体谱  ·  %2 箱有实测  ·  %3 箱重叠（跨状态 %6）  ·  %4 箱无实测  ·  %5 箱含估算</source>
            <translation>%1 spectra  ·  %2 bins measured  ·  %3 overlapping (%6 across settings)  ·  %4 unmeasured  ·  %5 with estimates</translation>
        </message>
        <message>
            <source>缺测类型</source>
            <translation>Gap type</translation>
        </message>
        <message>
            <source>箱数</source>
            <translation>Bins</translation>
        </message>
        <message>
            <source>无实测点</source>
            <translation>Unmeas.</translation>
        </message>
        <message>
            <source>无晶体</source>
            <translation>No crystal</translation>
        </message>
        <message>
            <source>强度无效</source>
            <translation>Invalid</translation>
        </message>
        <message>
            <source>已估算</source>
            <translation>Estimated</translation>
        </message>
        <message>
            <source>仍留空</source>
            <translation>Still empty</translation>
        </message>
        <message>
            <source>所列区间中缺少实测值的 q–能损网格点数，包含已估算点。</source>
            <translation>q and energy grid points without measurements, including estimates.</translation>
        </message>
        <message>
            <source>缺测区</source>
            <translation>Gaps</translation>
        </message>
        <message>
            <source>当前分箱的每个能损点都有实测值。</source>
            <translation>Every energy point in every current bin has a measurement.</translation>
        </message>
        <message>
            <source>共 %1 段。按相邻同类分箱归组，估算点仍计入无实测点。双击可定位到该段首箱。</source>
            <translation>%1 intervals grouped by gap type. Unmeasured counts include estimates. Double-click to select the first bin.</translation>
        </message>
        <message>
            <source>无晶体覆盖</source>
            <translation>No crystal coverage</translation>
        </message>
        <message>
            <source>无有效强度</source>
            <translation>No valid signal</translation>
        </message>
        <message>
            <source>能区不全</source>
            <translation>Partial energy range</translation>
        </message>
        <message>
            <source>自动</source>
            <translation>Auto</translation>
        </message>
        <message>
            <source>取消手动关联，恢复读取谱文件或同目录的 q 表。</source>
            <translation>Unlink the manual table and use geometry from the spectrum or its folder.</translation>
        </message>
    </context>
    <context>
        <name>ScanEnergy</name>
        <message>
            <source>重复</source>
            <translation>Repeated</translation>
        </message>
        <message>
            <source>疑似跳步</source>
            <translation>Possible gaps</translation>
        </message>
        <message>
            <source>反向</source>
            <translation>Reversed</translation>
        </message>
        <message>
            <source>无效</source>
            <translation>Invalid</translation>
        </message>
        <message>
            <source>弹性</source>
            <translation>Elastic</translation>
        </message>
        <message>
            <source>空气空白</source>
            <translation>Air blank</translation>
        </message>
        <message>
            <source>扫描</source>
            <translation>Scan</translation>
        </message>
        <message>
            <source>双探测器空帧</source>
            <translation>Both detectors empty</translation>
        </message>
        <message>
            <source>I₀ 用邻帧均值修复</source>
            <translation>I₀ repaired using adjacent frames</translation>
        </message>
        <message>
            <source>以下为原始帧索引，从 0 开始。重复或跳步标在后一帧。</source>
            <translation>Raw frame indices start at 0. Repeats and steps are marked on the later frame.</translation>
        </message>
        <message>
            <source>原始帧顺序和能量不变。插值前按能量排序，同一扫描内相同能量的强度取均值。超过非零步长中位数 1.5 倍的间隔仅标记为疑似跳步。</source>
            <translation>Original frame order and energies are preserved. Interpolation sorts by energy and averages signals at identical energies within each scan. Intervals over 1.5 times the median nonzero step are flagged as possible gaps.</translation>
        </message>
        <message>
            <source>能量 · %1</source>
            <translation>Energy · %1</translation>
        </message>
        <message>
            <source>双探测器空帧 %1</source>
            <translation>Both detectors empty %1</translation>
        </message>
        <message>
            <source>I₀ 邻帧均值修复 %1</source>
            <translation>I₀ midpoint repairs %1</translation>
        </message>
        <message>
            <source>能量轴包含非有限值或非正能量。</source>
            <translation>The energy axis contains non-finite or non-positive energies.</translation>
        </message>
        <message>
            <source>一维谱至少需要两个不同的能量值。</source>
            <translation>A 1D spectrum requires at least two distinct energies.</translation>
        </message>
        <message>
            <source>强度与能量的帧数不一致。</source>
            <translation>Intensity and energy frame counts do not match.</translation>
        </message>
    </context>
</TS>
