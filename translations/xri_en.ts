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
            <source>显示能量转移</source>
            <translation>Show energy transfer</translation>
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
            <source>能量坐标设置</source>
            <translation>Energy axis settings</translation>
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
            <source>积分强度（相对单位 × keV）</source>
            <translation>Integrated intensity (relative units × keV)</translation>
        </message>
        <message>
            <source>单能量 %1 · %2%3</source>
            <translation>Single energy %1 · %2%3</translation>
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
    </context>
    <context>
        <name>ComptonProcessing</name>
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
        <message><source>文件（%1）</source><translation>Files (%1)</translation></message>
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
            <source>自动识别光斑 ROI</source>
            <translation>Automatic Spot ROI Detection</translation>
        </message>
        <message>
            <source>浏览…</source>
            <translation>Browse…</translation>
        </message>
        <message>
            <source>扫描文件</source>
            <translation>Scan file</translation>
        </message>
        <message>
            <source>NeXus / HDF5 (*.nxs *.h5 *.hdf5);;所有文件 (*)</source>
            <translation>NeXus / HDF5 (*.nxs *.h5 *.hdf5);;All files (*)</translation>
        </message>
        <message>
            <source>Python 环境</source>
            <translation>Python environment</translation>
        </message>
        <message>
            <source>所有文件 (*)</source>
            <translation>All files (*)</translation>
        </message>
        <message>
            <source>模型权重</source>
            <translation>Model weights</translation>
        </message>
        <message>
            <source>XRI Mask R-CNN (*.pt);;所有文件 (*)</source>
            <translation>XRI Mask R-CNN (*.pt);;All files (*)</translation>
        </message>
        <message>
            <source>全部帧求和</source>
            <translation>Sum all frames</translation>
        </message>
        <message>
            <source>全部帧叠加（原始计数）</source>
            <translation>Sum All Frames (Raw Counts)</translation>
        </message>
        <message>
            <source>单帧（原始计数）</source>
            <translation>Single Frame (Raw Counts)</translation>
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
            <source>识别光斑</source>
            <translation>Detect Spots</translation>
        </message>
        <message>
            <source>取消</source>
            <translation>Cancel</translation>
        </message>
        <message>
            <source>导出掩膜与参数…</source>
            <translation>Export Masks and Measurements…</translation>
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
            <source>载入识别结果…</source>
            <translation>Load Saved Detection Results…</translation>
        </message>
        <message>
            <source>无法启动 Python。请核对环境路径。%1</source>
            <translation>Could not start Python. Check the environment path. %1</translation>
        </message>
        <message>
            <source>正在读取探测器数据…</source>
            <translation>Reading detector data…</translation>
        </message>
        <message>
            <source>正在识别光斑掩膜…</source>
            <translation>Detecting spot masks…</translation>
        </message>
        <message>
            <source>选择探测器和帧范围后运行识别。</source>
            <translation>Select a detector and frame range, then run detection.</translation>
        </message>
        <message>
            <source>请选择含 LAMBDA 或 MINIPIX 探测器数据的扫描文件。</source>
            <translation>Select a scan containing LAMBDA or MINIPIX detector data.</translation>
        </message>
        <message>
            <source>请指定含 PyTorch 和 torchvision 的 Python 环境及已训练的 XRI 模型。</source>
            <translation>Select a Python environment with PyTorch and torchvision and a trained XRI model.</translation>
        </message>
        <message>
            <source>无法建立识别工作目录。</source>
            <translation>Could not create the detection working directory.</translation>
        </message>
        <message>
            <source>无法载入 Mask R-CNN 推理脚本。</source>
            <translation>Could not load the Mask R-CNN inference script.</translation>
        </message>
        <message>
            <source>无法载入 Mask R-CNN 推理脚本：%1</source>
            <translation>Could not load the Mask R-CNN inference script: %1</translation>
        </message>
        <message>
            <source>正在生成掩膜…</source>
            <translation>Generating masks…</translation>
        </message>
        <message>
            <source>正在启动 Mask R-CNN…</source>
            <translation>Starting Mask R-CNN…</translation>
        </message>
        <message>
            <source>识别已取消</source>
            <translation>Detection canceled</translation>
        </message>
        <message>
            <source>识别已取消。</source>
            <translation>Detection canceled.</translation>
        </message>
        <message>
            <source>未生成掩膜</source>
            <translation>No masks generated</translation>
        </message>
        <message>
            <source>识别失败。%1</source>
            <translation>Detection failed. %1</translation>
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
            <source>导出掩膜与参数</source>
            <translation>Export Masks and Measurements</translation>
        </message>
        <message>
            <source>JSON (*.json)</source>
            <translation>JSON (*.json)</translation>
        </message>
        <message>
            <source>已保存掩膜与参数到 %1</source>
            <translation>Saved masks and measurements to %1</translation>
        </message>
        <message>
            <source>保存失败。%1</source>
            <translation>Could not save. %1</translation>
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
            <source>请选择含有效光斑的自动识别结果。</source>
            <translation>Select a detection result with valid spots.</translation>
        </message>
        <message>
            <source>识别结果的探测器尺寸无效。</source>
            <translation>The detector dimensions in the detection result are invalid.</translation>
        </message>
        <message>
            <source>识别结果的尺寸与原始扫描不一致。</source>
            <translation>The detection result dimensions do not match the original scan.</translation>
        </message>
        <message>
            <source>识别结果中的光斑编号、质心或掩膜无效。</source>
            <translation>The detection results contain an invalid spot ID, centroid, or mask.</translation>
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
            <source>载入已有方案…</source>
            <translation>Load Existing Scheme…</translation>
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
            <translation>Advance to the next unassigned crystal</translation>
        </message>
        <message>
            <source>保存ROI 方案…</source>
            <translation>Save Shared ROI Scheme…</translation>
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
            <source>光斑 %1 已匹配 %2。请先清除该晶体的匹配。</source>
            <translation>Spot %1 is already assigned to %2. Clear that crystal's assignment first.</translation>
        </message>
        <message>
            <source>%1 已匹配光斑 %2。</source>
            <translation>Assigned spot %2 to %1.</translation>
        </message>
        <message>
            <source>载入已有方案</source>
            <translation>Load Existing Scheme</translation>
        </message>
        <message>
            <source>载入会替换本窗口尚未保存的匹配。继续吗？</source>
            <translation>Loading will replace unsaved assignments in this window. Continue?</translation>
        </message>
        <message>
            <source>载入已有 ROI 方案</source>
            <translation>Load Existing ROI Scheme</translation>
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
            <source>晶体 %1 和 %2 共享探测器像素。请调整匹配或标记其中一个失效。</source>
            <translation>Crystals %1 and %2 share detector pixels. Change an assignment or mark one crystal invalid.</translation>
        </message>
        <message>
            <source>保存ROI 方案</source>
            <translation>Save Shared ROI Scheme</translation>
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
            <source>已保存ROI 方案：%1（手动匹配 %2 个，待设置 %3 个）</source>
            <translation>Shared ROI scheme saved: %1 (%2 manually matched, %3 unassigned)</translation>
        </message>
        <message>
            <source>已载入原方案。</source>
            <translation>Existing ROI scheme loaded.</translation>
        </message>
        <message>
            <source>请选择含 LAMBDA 或 MINIPIX 数据的文件。</source>
            <translation>Select a file with LAMBDA or MINIPIX data.</translation>
        </message>
        <message>
            <source>选择晶体后，点击对应光斑。</source>
            <translation>Select a crystal, then click its spot.</translation>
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
            <translation>Sum all frames (raw counts)</translation>
        </message>
        <message>
            <source>单帧（原始计数）</source>
            <translation>Single frame (raw counts)</translation>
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
            <translation>Advance to the next unassigned crystal</translation>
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
    </context>
    <context>
        <name>PlotUi</name>
        <message><source>保存图片</source><translation>Save Image</translation></message>
        <message><source>PNG 图像 (*.png)</source><translation>PNG image (*.png)</translation></message>
        <message><source>图片文件名须以 .png 结尾。</source><translation>The image filename must end in .png.</translation></message>
        <message><source>无法保存图片到 %1。</source><translation>Could not save the image to %1.</translation></message>
    </context>
    <context>
        <name>ScientificPlot</name>
        <message><source>左键框选放大</source><translation>Drag to Zoom</translation></message>
        <message><source>左键框选放大 · 滚轮缩放 · 双击复位</source><translation>Drag to zoom · Scroll to zoom · Double-click to reset</translation></message>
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
    </context>
    <context>
        <name>Spectroscopy</name>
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
            <source>能量必须严格单调；重复或多维网格数据不能直接作为一维谱处理。</source>
            <translation>Energy must be strictly monotonic. Repeated energies or multidimensional grids cannot be processed as a 1D spectrum.</translation>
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
        <message><source>留空时使用弹性扫描编号</source><translation>Defaults to the elastic scan number</translation></message>
        <message><source>请拟合并扣除当前谱，或应用已有背景。</source><translation>Fit and subtract the current spectrum, or apply a saved background.</translation></message>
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
        <message><source>各模组谱</source><translation>All module spectra</translation></message>
        <message><source>%1 模组谱</source><translation>%1 module spectrum</translation></message>
        <message><source>%1 模组单晶体谱</source><translation>%1 individual crystal spectra</translation></message>
        <message><source>%1（失效）</source><translation>%1 (inactive)</translation></message>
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
            <source>能量轴须严格单调。</source>
            <translation>The energy axis must be strictly monotonic.</translation>
        </message>
    </context>
    <context>
        <name>SpectrumPlot</name>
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
    </context>
    <context>
        <name>SpectrumProcessingPage</name>
        <message><source>应用至尚未扣除的谱（Ctrl 多选，Shift 连选）</source><translation>Apply to unprocessed spectra (Ctrl to toggle, Shift for a range)</translation></message>
        <message><source>正在应用 %1 的背景…</source><translation>Applying the background from %1…</translation></message>
        <message><source>%1 在 %2 eV 处缺少来源背景。</source><translation>The source background does not cover %1 at %2 eV.</translation></message>
        <message><source>已应用 %1 条谱，%2 条未应用。%3</source><translation>Applied to %1 spectra. Skipped %2. %3</translation></message>
        <message><source>已将背景应用到 %1 条谱。</source><translation>Applied the background to %1 spectra.</translation></message>
        <message><source>关闭</source><translation>Close</translation></message>
        <message><source>背景拟合状态</source><translation>Background Fit Status</translation></message>
        <message><source>扣除</source><translation>Subtract</translation></message>
        <message><source>请先完成当前谱的扣除，或在「背景拟合状态」应用已有背景。</source><translation>Subtract the current spectrum or apply a saved background in Background Fit Status.</translation></message>
        <message><source>当前谱没有有效采样点。</source><translation>This spectrum has no valid samples.</translation></message>
        <message><source>拟合能区内有 %1 个有效点，至少需要 %2 个。实测范围 %3–%4 eV。</source><translation>The fit windows contain %1 valid points. At least %2 are required. Measured range %3–%4 eV.</translation></message>
        <message><source>已保留 %1 的原谱。</source><translation>Kept the original spectrum for %1.</translation></message>
        <message><source>已扣除 %1 的背景。</source><translation>Subtracted the background from %1.</translation></message>
        <message><source>阶数 %1 · E₀ %2 eV · s %3 eV&#10;cₖ（从常数项起）= %4</source><translation>Order %1 · E₀ %2 eV · s %3 eV&#10;cₖ (constant term first) = %4</translation></message>
        <message><source>H %1 · E₀ %2 eV · w (FWHM) %3 eV · m %4</source><translation>H %1 · E₀ %2 eV · w (FWHM) %3 eV · m %4</translation></message>
        <message><source>a %1 · 壳层 %2&#10;HF 表 %3 · 组分 %4</source><translation>a %1 · Shells %2&#10;HF table %3 · Composition %4</translation></message>
        <message><source>a %1 · r %2 a.u. · d %3 a.u.</source><translation>a %1 · r %2 a.u. · d %3 a.u.</translation></message>
        <message><source>分析器能量 %1 keV · 散射角 %2° · C(E) 为截面修正因子</source><translation>Analyzer energy %1 keV · Scattering angle %2° · C(E) is the cross-section correction factor</translation></message>
        <message><source>有效拟合能区 %1 eV · R² %2</source><translation>Effective fit windows %1 eV · R² %2</translation></message>
        <message><source>背景来源 %1</source><translation>Background source %1</translation></message>
        <message><source>处理层级</source><translation>Scope</translation></message>
        <message><source>谱</source><translation>Spectrum</translation></message>
        <message><source>扣除状态</source><translation>Subtraction status</translation></message>
        <message><source>应用至尚未扣除的谱</source><translation>Apply to an unprocessed spectrum</translation></message>
        <message><source>应用背景</source><translation>Apply Background</translation></message>
        <message><source>已扣除</source><translation>Subtracted</translation></message>
        <message><source>已拟合，未扣除</source><translation>Fitted, awaiting subtraction</translation></message>
        <message><source>已保留原谱</source><translation>Original retained</translation></message>
        <message><source>未拟合</source><translation>Unfitted</translation></message>
        <message><source>当前扣除结果采用的背景</source><translation>Background used for the current result</translation></message>
        <message><source>非对称修正的拟合能区须覆盖 pz = 0 两侧。</source><translation>The asymmetry fit windows must cover both sides of pz = 0.</translation></message>
        <message><source>此谱尚无已保存的背景拟合。</source><translation>There is no saved background fit for this spectrum.</translation></message>
        <message><source>来源背景未覆盖目标的 %1 eV 采样点。</source><translation>The source background does not cover the target sample at %1 eV.</translation></message>
        <message><source>已将 %1 的背景应用到 %2。</source><translation>Applied the background from %1 to %2.</translation></message>
        <message><source>%1（有符号对数）</source><translation>%1 (signed log)</translation></message>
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
            <source>正在整理原谱…</source>
            <translation>Preparing original spectra…</translation>
        </message>
        <message>
            <source>已保留 %1 条原谱。</source>
            <translation>Kept %1 original spectra.</translation>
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
            <translation>Input and background components</translation>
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
            <translation>Input spectra</translation>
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
            <source>正在保存扣除结果…</source>
            <translation>Saving background-subtracted results…</translation>
        </message>
        <message>
            <source>已保存扣除结果 %1。</source>
            <translation>Saved background-subtracted results %1.</translation>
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
            <translation>Background-subtracted results</translation>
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
    </context>
    <context>
        <name>SpectralMaskDialog</name>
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
        <message><source>收起参数面板</source><translation>Collapse parameters</translation></message>
        <message><source>展开参数面板</source><translation>Expand parameters</translation></message>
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
        <name>RunDirectory</name>
        <message>
            <source>未登记的产物 %1，请在 ArtifactCatalog 登记。</source>
            <translation>Unregistered artifact %1. Add it to ArtifactCatalog.</translation>
        </message>
    </context>
    <context>
        <name>CompareCanvas</name>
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
            <source>前边区内没有可用能量点。</source>
            <translation>There are no usable energy points in the pre-edge range.</translation>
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
            <source>双击色带精确输入。按 ↑ / ↓ 微调。</source>
            <translation>Double-click the band for exact limits. Press ↑ or ↓ to adjust.</translation>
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
            <source>边跃</source>
            <translation>Edge Step</translation>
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
            <source>前边区</source>
            <translation>Pre-edge</translation>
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
            <translation>Figure Width</translation>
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
            <source>归一化窗口</source>
            <translation>Normalization window</translation>
        </message>
        <message>
            <source>前边区窗口</source>
            <translation>Pre-edge window</translation>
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
            <source>缺 run.json · legacy</source>
            <translation>Missing run.json · legacy</translation>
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
</TS>
