param([Parameter(Mandatory)][string]$Directory)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $Directory).Path
$entries = @(Get-ChildItem -LiteralPath $root -Force -File |
    Where-Object { $_.Extension -in '.exe', '.cmd', '.bat', '.ps1', '.lnk', '.com', '.vbs' })
if ($entries.Count -ne 1 -or $entries[0].Name -ne 'XRI.exe') {
    throw "Only XRI.exe may launch from the package root. Found: $($entries.Name -join ', ')"
}
$programs = @(Get-ChildItem -LiteralPath $root -File -Recurse -Force -Filter 'XRI*.exe' |
    ForEach-Object { $_.FullName.Substring($root.Length + 1) })
if (Compare-Object @('XRI.exe', 'helpers\XRISpot.exe') $programs) {
    throw "Unexpected XRI executables: $($programs -join ', ')"
}
foreach ($file in 'helpers\qt.conf', 'helpers\c10.dll', 'helpers\torch.dll', 'helpers\torch_cpu.dll',
        'helpers\libiomp5md.dll', 'helpers\xri_openblas64.dll', 'models\roi-maskrcnn.safetensors',
        'Qt6Core.dll', 'Qt6Gui.dll', 'platforms\qwindows.dll', 'shortcuts\Start_Spectroscopy.cmd',
        'shortcuts\Start_Prediction.cmd', 'shortcuts\Start_AirImage.cmd', 'shortcuts\Start_QMerge.cmd',
        'docs\q-merge.md') {
    if (!(Test-Path -LiteralPath (Join-Path $root $file) -PathType Leaf)) { throw "Missing $file" }
}
foreach ($script in Get-ChildItem -LiteralPath "$root\shortcuts" -Filter '*.cmd' -File) {
    $text = Get-Content -LiteralPath $script.FullName -Raw
    if (!$text.Contains('start "" "%~dp0..\XRI.exe"')) { throw "Wrong launcher in $($script.Name)" }
    foreach ($target in [regex]::Matches($text, '"%~dp0([^"]+)"')) {
        if (!(Test-Path -LiteralPath (Join-Path $script.DirectoryName $target.Groups[1].Value) -PathType Leaf)) {
            throw "Missing target $($target.Value) in $($script.Name)"
        }
    }
}
