# Windows x64 CPU SDK for the native XRI spot detector. No package manager required.
param(
    [string]$Destination = (Join-Path (Split-Path $PSScriptRoot -Parent) '.deps\roi-native'),
    [string]$ArchiveDirectory = (Join-Path (Split-Path $PSScriptRoot -Parent) 'build\roi-sdk-downloads'),
    [switch]$Offline
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$visionCommit = '8ac84ee75afb1c327902156b5336f56ad63b7e2f'
$vision = "vision-$visionCommit"
$tar = (Get-Command tar.exe -CommandType Application | Select-Object -First 1).Source
New-Item -ItemType Directory -Path $Destination, $ArchiveDirectory -Force | Out-Null
$Destination = (Resolve-Path -LiteralPath $Destination).Path
$ArchiveDirectory = (Resolve-Path -LiteralPath $ArchiveDirectory).Path

function Get-RoiArchive([string]$Name, [string]$Uri, [string]$Digest) {
    $path = Join-Path $ArchiveDirectory $Name
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) {
        if ($Offline) { throw "Missing cached archive $path" }
        $part = "$path.$([guid]::NewGuid()).part"
        try {
            & curl.exe --proto '=https' --proto-redir '=https' --fail --show-error --silent --location --retry 3 --output $part $Uri
            if ($LASTEXITCODE) { throw "Could not download $Name" }
            if ((Get-FileHash -LiteralPath $part -Algorithm SHA256).Hash -ne $Digest) {
                throw "SHA-256 mismatch for $Name"
            }
            Move-Item -LiteralPath $part -Destination $path
        } finally {
            if (Test-Path -LiteralPath $part) { Remove-Item -LiteralPath $part }
        }
    } elseif ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $Digest) {
        throw "SHA-256 mismatch for $path. Check the cached archive before retrying."
    }
    return $path
}

$torch = Get-RoiArchive 'libtorch-cpu.zip' 'https://download.pytorch.org/libtorch/cpu/libtorch-win-shared-with-deps-2.10.0%2Bcpu.zip' '6125E881930A983F77B0C72E291AF2908D54D454CF662F81641076F41713B562'
$ops = Get-RoiArchive 'vision-8ac84ee.tar.gz' "https://codeload.github.com/pytorch/vision/tar.gz/$visionCommit" '98FC4A4873999A7886DFC3142A63ED70BDDA4434AF6C51D88242274DF6424D85'
# The archive supplies the exact native ILP64 BLAS used for the reference ellipse fit.
# Extract only the standalone DLL and its license.
$blas = Get-RoiArchive 'openblas64.zip' 'https://files.pythonhosted.org/packages/21/8c/5e1b2f6029044c8ece2c58b65146575003a4e75d099189f1f9460d39a8f6/scipy_openblas64-0.3.34.237.2-py3-none-win_amd64.whl' 'A9115196D496C31DB5065144B214D2906835843BD150B25EA175051993F0C44D'
& $tar -xf $torch --exclude '*.py' -C $Destination 'libtorch/include' 'libtorch/lib' 'libtorch/share' 'libtorch/build-version' 'libtorch/build-hash'
if ($LASTEXITCODE) { throw 'Could not extract LibTorch.' }
& $tar -xzf $ops -C $Destination "$vision/torchvision/csrc/ops" "$vision/torchvision/csrc/macros.h" "$vision/LICENSE"
if ($LASTEXITCODE) { throw 'Could not extract torchvision C++ sources.' }
New-Item -ItemType Directory -Path "$Destination\openblas", "$Destination\notices\openblas" -Force | Out-Null
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [IO.Compression.ZipFile]::OpenRead($blas)
try {
    [IO.Compression.ZipFileExtensions]::ExtractToFile($zip.GetEntry('scipy_openblas64/lib/libscipy_openblas64_.dll'), "$Destination\openblas\libscipy_openblas64_.dll", $true)
    [IO.Compression.ZipFileExtensions]::ExtractToFile($zip.GetEntry('scipy_openblas64-0.3.34.237.2.dist-info/licenses/LICENSE.txt'), "$Destination\notices\openblas\LICENSE.txt", $true)
} finally {
    $zip.Dispose()
}
foreach ($package in 'libtorch', 'intel-openmp') {
    New-Item -ItemType Directory -Path "$Destination\notices\$package" -Force | Out-Null
    Get-ChildItem -LiteralPath "$projectRoot\assets\licenses\roi\$package" -File | Copy-Item -Destination "$Destination\notices\$package" -Force
}
Write-Host "Native ROI SDK ready in $Destination"
