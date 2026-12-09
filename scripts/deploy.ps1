param(
    [string]$QtRoot = "$env:USERPROFILE\miniconda3\envs\xrsabre\Library",
    [string]$Hdf5Root = $QtRoot,
    [string]$BuildDirectory = 'build',
    [string]$OutputDirectory = 'dist\XRI',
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
& "$PSScriptRoot\build.ps1" -QtRoot $QtRoot -Hdf5Root $Hdf5Root -BuildDirectory $BuildDirectory -Test
if (![IO.Path]::IsPathRooted($BuildDirectory)) { $BuildDirectory = Join-Path $projectRoot $BuildDirectory }
if (![IO.Path]::IsPathRooted($OutputDirectory)) { $OutputDirectory = Join-Path $projectRoot $OutputDirectory }
$executables = @('XRI.exe', 'XRICompare.exe', 'XRIPrediction.exe', 'xri_artifacts.exe')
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
    New-Item -ItemType Directory -Path $OutputDirectory -Force | Out-Null
    foreach ($executable in $executables) {
        Copy-Item -LiteralPath $deploySources[$executable] -Destination (Join-Path $OutputDirectory $executable) -Force
    }
} finally {
    foreach ($signingCopy in $signingCopies) {
        if (Test-Path -LiteralPath $signingCopy) { Remove-Item -LiteralPath $signingCopy }
    }
}
$modelSource = "$projectRoot\build\roi-maskrcnn\roi-maskrcnn.pt"
if (Test-Path -LiteralPath $modelSource -PathType Leaf) {
    $modelDirectory = Join-Path $OutputDirectory 'models'
    New-Item -ItemType Directory -Path $modelDirectory -Force | Out-Null
    Copy-Item -LiteralPath $modelSource -Destination $modelDirectory -Force
} else {
    Write-Warning "ROI model weights were not found at $modelSource; spot detection keeps its previous weights."
}
$foilDirectory = Join-Path $OutputDirectory 'calibration'
New-Item -ItemType Directory -Path $foilDirectory -Force | Out-Null
Copy-Item -LiteralPath "$projectRoot\assets\calibration\target_kapton_55.calibration.h5",
                       "$projectRoot\assets\calibration\target_kapton_55.roi.json" -Destination $foilDirectory -Force
$deployTool = @("$QtRoot\bin\windeployqt.exe", "$QtRoot\lib\qt6\bin\windeployqt.exe") | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if (!$deployTool) { throw 'windeployqt.exe was not found in the Qt SDK.' }
$qtpaths = @("$QtRoot\bin\qtpaths6.exe", "$QtRoot\bin\qtpaths.exe", "$QtRoot\lib\qt6\bin\qtpaths6.exe") | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
& $deployTool --qtpaths $qtpaths --release --no-translations --no-opengl-sw --compiler-runtime "$OutputDirectory\XRI.exe"
if ($LASTEXITCODE) { throw 'Qt deployment failed.' }
& $deployTool --qtpaths $qtpaths --release --no-translations --no-opengl-sw --compiler-runtime "$OutputDirectory\XRICompare.exe"
if ($LASTEXITCODE) { throw 'XRICompare Qt deployment failed.' }
& $deployTool --qtpaths $qtpaths --release --no-translations --no-opengl-sw --compiler-runtime "$OutputDirectory\XRIPrediction.exe"
if ($LASTEXITCODE) { throw 'XRIPrediction Qt deployment failed.' }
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
& $cmake "-DAPP=$OutputDirectory/XRICompare.exe" "-DOUTPUT=$OutputDirectory" "-DSEARCH_PATHS=$QtRoot/bin;$QtRoot/lib/qt6/bin" -P "$PSScriptRoot\copy-runtime.cmake"
if ($LASTEXITCODE) { throw 'XRICompare runtime dependency deployment failed.' }
& $cmake "-DAPP=$OutputDirectory/XRIPrediction.exe" "-DOUTPUT=$OutputDirectory" "-DSEARCH_PATHS=$QtRoot/bin;$Hdf5Root/bin;$QtRoot/lib/qt6/bin" -P "$PSScriptRoot\copy-runtime.cmake"
if ($LASTEXITCODE) { throw 'XRIPrediction runtime dependency deployment failed.' }
Copy-Item -LiteralPath "$projectRoot\README.md", "$projectRoot\LICENSE", "$projectRoot\THIRD_PARTY.md" -Destination $OutputDirectory -Force
$docsDirectory = Join-Path $OutputDirectory 'docs'
New-Item -ItemType Directory -Path $docsDirectory -Force | Out-Null
Copy-Item -LiteralPath "$projectRoot\docs\data-layout.md", "$projectRoot\docs\artifacts.json",
    "$projectRoot\docs\spectrum-comparison.md", "$projectRoot\docs\spectrum-prediction.md" -Destination $docsDirectory -Force
# The portable app loads the Mask R-CNN inference script from scripts/ next to the
# executable and falls back to the embedded copy, so users can inspect or replace it.
$scriptsDirectory = Join-Path $OutputDirectory 'scripts'
New-Item -ItemType Directory -Path $scriptsDirectory -Force | Out-Null
Copy-Item -LiteralPath "$projectRoot\scripts\roi_maskrcnn.py", "$projectRoot\scripts\export-foil-preset.py",
    "$projectRoot\scripts\plot-dabax-benchmark.py" -Destination $scriptsDirectory -Force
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
Write-Host "Ready: $OutputDirectory\XRI.exe"
Write-Host "Ready: $OutputDirectory\XRICompare.exe"
Write-Host "Ready: $OutputDirectory\XRIPrediction.exe"
Write-Host "Ready: $OutputDirectory\xri_artifacts.exe"
