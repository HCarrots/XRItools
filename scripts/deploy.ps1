param(
    [string]$QtRoot = "$env:USERPROFILE\miniconda3\envs\xrsabre\Library",
    [string]$Hdf5Root = $QtRoot,
    [string]$BuildDirectory = 'build',
    [string]$OutputDirectory = 'dist\XRI',
    [string]$RoiSdk,
    [string]$SigningCertificateThumbprint,
    [string]$TimestampUrl = 'http://timestamp.digicert.com'
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$certificate = $null
$signTool = $null
$machineStore = $false
if ($PSBoundParameters.ContainsKey('SigningCertificateThumbprint')) {
    $thumbprint = $SigningCertificateThumbprint.Trim() -replace '\s', ''
    if ($thumbprint -notmatch '^[0-9a-f]{40}$') {
        throw 'SigningCertificateThumbprint must be a 40-digit hexadecimal certificate thumbprint.'
    }
    $now = Get-Date
    foreach ($store in @('CurrentUser','LocalMachine')) {
        $certificate = Get-ChildItem -Path "Cert:\$store\My" -CodeSigningCert |
            Where-Object { $_.Thumbprint -eq $thumbprint -and $_.HasPrivateKey -and
                $_.NotBefore -le $now -and $_.NotAfter -gt $now } | Select-Object -First 1
        if ($certificate) {
            $machineStore = $store -eq 'LocalMachine'
            break
        }
    }
    if (!$certificate) {
        throw 'No valid code-signing certificate with a private key matches the requested thumbprint. The portable executable was not changed.'
    }
    $signTool = (Get-Command signtool.exe -CommandType Application -ErrorAction SilentlyContinue |
        Select-Object -First 1).Source
    if (!$signTool) {
        $sdk = "${env:ProgramFiles(x86)}\Windows Kits\10\bin"
        $signTool = (Get-ChildItem -LiteralPath $sdk -Filter signtool.exe -File -Recurse -ErrorAction SilentlyContinue |
            Where-Object DirectoryName -Like '*\x64' | Sort-Object FullName -Descending | Select-Object -First 1).FullName
    }
    if (!$signTool) { throw 'SignTool was not found. Install the Windows SDK signing tools.' }
    if ($TimestampUrl -notmatch '^https?://[^\s]+$') { throw 'TimestampUrl must be an HTTP or HTTPS timestamp service URL.' }
}
if (!$RoiSdk) { $RoiSdk = Join-Path $projectRoot '.deps\roi-native' }
& "$PSScriptRoot\build.ps1" -QtRoot $QtRoot -Hdf5Root $Hdf5Root -BuildDirectory $BuildDirectory -Test -RoiSdk $RoiSdk
$RoiSdk = (Resolve-Path -LiteralPath $RoiSdk).Path
if (![IO.Path]::IsPathRooted($BuildDirectory)) { $BuildDirectory = Join-Path $projectRoot $BuildDirectory }
if (![IO.Path]::IsPathRooted($OutputDirectory)) { $OutputDirectory = Join-Path $projectRoot $OutputDirectory }
$executables = @('XRI.exe', 'helpers\XRISpot.exe')
$helperDirectory = Join-Path $OutputDirectory 'helpers'
$helperDlls = @('c10.dll', 'torch_cpu.dll', 'torch.dll', 'libiomp5md.dll', 'xri_openblas64.dll')
$upgrading = Test-Path -LiteralPath "$OutputDirectory\XRI.exe" -PathType Leaf
$deploySources = @{}
$signingCopies = @()
try {
    foreach ($executable in $executables) {
        $source = Join-Path $BuildDirectory $executable
        if ($certificate) {
            $signingCopy = Join-Path $BuildDirectory ("{0}-sign-{1}.exe" -f [IO.Path]::GetFileNameWithoutExtension($executable), [Guid]::NewGuid())
            $signingCopies += $signingCopy
            Copy-Item -LiteralPath $source -Destination $signingCopy
            $signArgs = @('sign', '/sha1', $thumbprint, '/fd', 'SHA256', '/tr', $TimestampUrl, '/td', 'SHA256')
            if ($machineStore) { $signArgs += '/sm' }
            & $signTool @signArgs $signingCopy
            if ($LASTEXITCODE -ne 0) { throw "Authenticode signing failed for $executable." }
            & $signTool verify /pa /tw /v $signingCopy
            if ($LASTEXITCODE -ne 0) { throw "Authenticode verification failed for $executable." }
            $source = $signingCopy
        }
        $deploySources[$executable] = $source
    }
    New-Item -ItemType Directory -Path $helperDirectory -Force | Out-Null
    foreach ($executable in $executables) {
        Copy-Item -LiteralPath $deploySources[$executable] -Destination (Join-Path $OutputDirectory $executable) -Force
    }
} finally {
    foreach ($signingCopy in $signingCopies) {
        if (Test-Path -LiteralPath $signingCopy) { Remove-Item -LiteralPath $signingCopy }
    }
}
$models = Join-Path $OutputDirectory 'models'
New-Item -ItemType Directory -Force -Path $models | Out-Null
Copy-Item -LiteralPath "$BuildDirectory\models\roi-maskrcnn.safetensors" -Destination $models -Force
foreach ($dll in $helperDlls) {
    Copy-Item -LiteralPath (Join-Path "$BuildDirectory\helpers" $dll) -Destination $helperDirectory -Force
}
Copy-Item -LiteralPath "$projectRoot\assets\helpers\qt.conf" -Destination $helperDirectory -Force
$runtimeNotices = Join-Path $OutputDirectory 'licenses'
New-Item -ItemType Directory -Path "$runtimeNotices\torchvision" -Force | Out-Null
Get-ChildItem -LiteralPath "$RoiSdk\notices" -Directory | Copy-Item -Destination $runtimeNotices -Recurse -Force
Copy-Item -LiteralPath "$RoiSdk\vision-8ac84ee75afb1c327902156b5336f56ad63b7e2f\LICENSE" -Destination "$runtimeNotices\torchvision" -Force
$foilDirectory = Join-Path $OutputDirectory 'calibration'
New-Item -ItemType Directory -Path $foilDirectory -Force | Out-Null
Copy-Item -LiteralPath "$projectRoot\assets\calibration\target_kapton_55.calibration.h5",
                       "$projectRoot\assets\calibration\target_kapton_55.roi.json" -Destination $foilDirectory -Force
$deployTool = @("$QtRoot\bin\windeployqt.exe", "$QtRoot\lib\qt6\bin\windeployqt.exe") | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if (!$deployTool) { throw 'windeployqt.exe was not found in the Qt SDK.' }
$qtpaths = @("$QtRoot\bin\qtpaths6.exe", "$QtRoot\bin\qtpaths.exe", "$QtRoot\lib\qt6\bin\qtpaths6.exe") | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
& $deployTool --qtpaths $qtpaths --release --no-translations --no-opengl-sw --compiler-runtime "$OutputDirectory\XRI.exe"
if ($LASTEXITCODE) { throw 'Qt deployment failed.' }
# Some Qt SDKs include the redistributable installer alongside the runtime DLLs.
foreach ($installer in Get-ChildItem -LiteralPath $OutputDirectory -Filter 'vc_redist*.exe' -File) {
    $runtime = Join-Path $OutputDirectory 'runtime'
    New-Item -ItemType Directory -Path $runtime -Force | Out-Null
    Move-Item -LiteralPath $installer.FullName -Destination (Join-Path $runtime $installer.Name) -Force
}
$qtTranslations = & $qtpaths --query QT_INSTALL_TRANSLATIONS
if ($LASTEXITCODE -eq 0 -and $qtTranslations) {
    $qtChinese = Join-Path $qtTranslations 'qtbase_zh_CN.qm'
    if (Test-Path -LiteralPath $qtChinese -PathType Leaf) {
        $translationDirectory = Join-Path $OutputDirectory 'translations'
        New-Item -ItemType Directory -Path $translationDirectory -Force | Out-Null
        Copy-Item -LiteralPath $qtChinese -Destination $translationDirectory -Force
    }
}
$cmake = (Get-Command cmake.exe -ErrorAction SilentlyContinue).Source
if (!$cmake) { $cmake = (Get-ChildItem -LiteralPath "$env:ProgramFiles\Microsoft Visual Studio" -Filter cmake.exe -Recurse | Select-Object -First 1).FullName }
& $cmake "-DAPP=$OutputDirectory/XRI.exe" "-DOUTPUT=$OutputDirectory" "-DSEARCH_PATHS=$QtRoot/bin;$Hdf5Root/bin;$QtRoot/lib/qt6/bin" -P "$PSScriptRoot\copy-runtime.cmake"
if ($LASTEXITCODE) { throw 'Runtime dependency deployment failed.' }
& $cmake "-DAPP=$helperDirectory/XRISpot.exe" "-DOUTPUT=$helperDirectory" "-DSHARED_RUNTIME=$OutputDirectory" "-DSEARCH_PATHS=$helperDirectory;$OutputDirectory;$QtRoot/bin;$Hdf5Root/bin;$QtRoot/lib/qt6/bin" -P "$PSScriptRoot\copy-runtime.cmake"
if ($LASTEXITCODE) { throw 'Native spot detection runtime deployment failed.' }
Copy-Item -LiteralPath "$projectRoot\README.md", "$projectRoot\LICENSE", "$projectRoot\THIRD_PARTY.md" -Destination $OutputDirectory -Force
$docsDirectory = Join-Path $OutputDirectory 'docs'
New-Item -ItemType Directory -Path $docsDirectory -Force | Out-Null
Copy-Item -LiteralPath "$projectRoot\docs\workbench.md" -Destination $docsDirectory -Force
Copy-Item -LiteralPath "$projectRoot\docs\air-image.md" -Destination $docsDirectory -Force
Copy-Item -LiteralPath "$projectRoot\docs\spectrum-prediction.md" -Destination $docsDirectory -Force
Copy-Item -LiteralPath "$projectRoot\docs\q-merge.md" -Destination $docsDirectory -Force
Copy-Item -LiteralPath "$projectRoot\docs\native-spot-roi.md" -Destination $docsDirectory -Force
$shortcuts = Join-Path $OutputDirectory 'shortcuts'
New-Item -ItemType Directory -Path $shortcuts -Force | Out-Null
Get-ChildItem -LiteralPath $PSScriptRoot -Filter 'Start_*.cmd' -File | Copy-Item -Destination $shortcuts -Force
# Native font substitution on some Windows systems collapses the two bundled Noto Sans faces.
Copy-Item -LiteralPath "$projectRoot\assets\qt.conf" -Destination $OutputDirectory -Force
Copy-Item -LiteralPath "$projectRoot\docs\data-layout.md", "$projectRoot\docs\artifacts.json", "$projectRoot\docs\spectrum-comparison.md", "$projectRoot\docs\spectroscopy-air.md", "$projectRoot\docs\spectroscopy-extraction.md" -Destination $docsDirectory -Force
# Conda packages retain their upstream notices in the package cache.
$binaryNames = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
Get-ChildItem -LiteralPath $OutputDirectory -Recurse -Filter '*.dll' | ForEach-Object { [void]$binaryNames.Add($_.Name) }
foreach ($prefix in @((Split-Path $QtRoot -Parent), (Split-Path $Hdf5Root -Parent)) | Select-Object -Unique) {
    $metadataDirectory = Join-Path $prefix 'conda-meta'
    if (!(Test-Path -LiteralPath $metadataDirectory)) { continue }
    foreach ($record in Get-ChildItem -LiteralPath $metadataDirectory -Filter '*.json') {
        $metadata = Get-Content -LiteralPath $record.FullName -Raw | ConvertFrom-Json
        $matchesBinary = $false
        foreach ($entry in $metadata.files) {
            if ($binaryNames.Contains([IO.Path]::GetFileName($entry))) { $matchesBinary = $true; break }
        }
        if (!$matchesBinary) { continue }
        $cachePath = $metadata.extracted_package_dir
        if (!$cachePath) { $cachePath = $metadata.link.source }
        if (!$cachePath) { continue }
        $notices = Join-Path $cachePath 'info\licenses'
        if (Test-Path -LiteralPath $notices) {
            $destination = Join-Path $OutputDirectory ('licenses\' + $metadata.name)
            New-Item -ItemType Directory -Path $destination -Force | Out-Null
            Get-ChildItem -LiteralPath $notices | Copy-Item -Destination $destination -Recurse -Force
        }
    }
}
$eigenNotices = Join-Path $OutputDirectory 'licenses\eigen3'
$tbbNotices = Join-Path $OutputDirectory 'licenses\tbb'
if (!(Test-Path -LiteralPath (Join-Path $tbbNotices 'LICENSE.txt')) -and
    !(Test-Path -LiteralPath (Join-Path $tbbNotices 'LICENSE'))) {
    New-Item -ItemType Directory -Path $tbbNotices -Force | Out-Null
    Copy-Item -LiteralPath "$projectRoot\third_party\onetbb\LICENSE" -Destination $tbbNotices -Force
}
New-Item -ItemType Directory -Path $eigenNotices -Force | Out-Null
Copy-Item -LiteralPath "$projectRoot\third_party\eigen3\COPYING.MPL2", "$projectRoot\third_party\eigen3\COPYING.README", "$projectRoot\third_party\eigen3\COPYING.BSD" -Destination $eigenNotices -Force
$lucideNotices = Join-Path $OutputDirectory 'licenses\lucide'
New-Item -ItemType Directory -Path $lucideNotices -Force | Out-Null
Copy-Item -LiteralPath "$projectRoot\assets\lucide\LICENSE", "$projectRoot\assets\lucide\LICENSE.feather" -Destination $lucideNotices -Force
$dabaxNotices = Join-Path $OutputDirectory 'licenses\dabax'
$fontNotices = Join-Path $OutputDirectory 'licenses\fonts'
New-Item -ItemType Directory -Path $fontNotices -Force | Out-Null
Copy-Item -LiteralPath "$projectRoot\assets\fonts\NotoSans-OFL.txt", "$projectRoot\assets\fonts\SourceHanSans-OFL.txt" -Destination $fontNotices -Force
New-Item -ItemType Directory -Path $dabaxNotices -Force | Out-Null
Copy-Item -LiteralPath "$projectRoot\third_party\dabax\LICENSE", "$projectRoot\third_party\dabax\xraylib-LICENSE" -Destination $dabaxNotices -Force
$imagingDocs = Join-Path $OutputDirectory 'docs'
New-Item -ItemType Directory -Path $imagingDocs -Force | Out-Null
Copy-Item -LiteralPath "$projectRoot\docs\imaging-migration.md", "$projectRoot\docs\imaging-comparison.json" -Destination $imagingDocs -Force
Copy-Item -LiteralPath "$projectRoot\docs\absorption-and-concentration.md" -Destination $imagingDocs -Force
Copy-Item -LiteralPath "$projectRoot\docs\direct-tomography-mode.md" -Destination $imagingDocs -Force
Copy-Item -LiteralPath "$projectRoot\docs\compute-acceleration.md" -Destination $imagingDocs -Force
foreach ($example in @('DT_Be_ROI.txt', 'imaging.15469.json')) {
    $source = Join-Path "$projectRoot\examples" $example
    if (Test-Path -LiteralPath $source -PathType Leaf) {
        Copy-Item -LiteralPath $source -Destination $OutputDirectory -Force
    }
}
# Only include demo shortcuts when their simulated input is available.
$demos = @{
    'Demo_AirFrames.cmd' = @('air\Simulated-MINIPIX.nxs', '--air-method dcp-low {0}')
    'Demo_AirImage.cmd' = @('air\Simulated-MINIPIX.nxs', '--air-scattering {0}')
    'Demo_AutoROI.cmd' = @('roi\Crystal75.xri', '--project {0}')
    'Demo_FrameSum.cmd' = @('roi\Crystal75.data\Data\9001_scan_20261226000000_1.nxs', '--dataset /entry/data/D_LAMBDA --sum-frames all {0}')
    'Demo_Prediction.cmd' = @('project\CarbonStudy.xri', '--project {0} --prediction')
    'Demo_Spectroscopy.cmd' = @('project\CarbonStudy.xri', '--project {0} --spectroscopy')
}
if (Test-Path -LiteralPath "$OutputDirectory\examples\q_merge\Simulated-42deg.h5" -PathType Leaf) {
    $demos['Demo_QMerge.cmd'] = @('q_merge\Simulated-35deg.h5', '--q-merge --q-source {0} --q-source "%~dp0..\examples\q_merge\Simulated-42deg.h5"')
}
foreach ($demo in $demos.GetEnumerator()) {
    $sample, $options = $demo.Value
    if (Test-Path -LiteralPath (Join-Path "$OutputDirectory\examples" $sample) -PathType Leaf) {
        $arguments = $options -f ('"%~dp0..\examples\' + $sample + '"')
        @('@echo off', ('start "" "%~dp0..\XRI.exe" ' + $arguments + ' %*')) |
            Set-Content -LiteralPath (Join-Path $shortcuts $demo.Key) -Encoding ascii
    }
}
# Retire only files shipped at the root of an earlier portable build. Keep a
# backup outside the package, including any edits to the old command files.
if ($upgrading) {
    $retired = @('XRICompare.exe', 'XRISpot.exe', 'Start_AirImage.cmd', 'Start_Prediction.cmd',
                 'Start_Spectroscopy.cmd') + $helperDlls + @($demos.Keys)
    $backup = Join-Path $BuildDirectory ("previous-layout-" + [Guid]::NewGuid())
    foreach ($name in $retired) {
        $old = Join-Path $OutputDirectory $name
        if (Test-Path -LiteralPath $old -PathType Leaf) {
            New-Item -ItemType Directory -Path $backup -Force | Out-Null
            Move-Item -LiteralPath $old -Destination $backup
        }
    }
}
& "$PSScriptRoot\check-portable.ps1" -Directory $OutputDirectory
Write-Host "Ready: $OutputDirectory\XRI.exe"
