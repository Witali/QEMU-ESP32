[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$IdfPath,
    [Parameter(Mandatory)][string]$IdfToolsPath,
    [Parameter(Mandatory)][string]$Output
)
$ErrorActionPreference = 'Stop'
$project = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../tests/esp32_dac_continuous'))
$Output = [IO.Path]::GetFullPath($Output)
$env:IDF_PATH = [IO.Path]::GetFullPath($IdfPath)
$env:IDF_TOOLS_PATH = [IO.Path]::GetFullPath($IdfToolsPath)
$env:IDF_COMPONENT_MANAGER = '0'
$env:PYTHONNOUSERSITE = '1'
$env:PYTHONUTF8 = '1'
$python = Get-ChildItem -LiteralPath (Join-Path $IdfToolsPath 'python_env') -Filter '*env' -Directory |
    ForEach-Object { Join-Path $_.FullName 'Scripts/python.exe' } |
    Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if (!$python) { throw 'ESP-IDF Python environment was not found' }
$env:IDF_PYTHON_ENV_PATH = Split-Path (Split-Path $python)
$romElf = Get-ChildItem -LiteralPath (Join-Path $IdfToolsPath 'tools/esp-rom-elfs') -Filter 'esp32_rev300_rom.elf' -File -Recurse |
    Sort-Object FullName | Select-Object -Last 1
if (!$romElf) { throw 'ESP32 ROM ELF tool was not found' }
$env:ESP_ROM_ELF_DIR = $romElf.DirectoryName
$toolDirectories = @('cmake','ninja','xtensa-esp-elf') | ForEach-Object {
    $toolGroup = $_
    $toolName = if ($toolGroup -eq 'xtensa-esp-elf') { 'xtensa-esp-elf-gcc.exe' } else { "$toolGroup.exe" }
    $tool = Get-ChildItem -LiteralPath (Join-Path $IdfToolsPath "tools/$toolGroup") -Filter $toolName -File -Recurse |
        Sort-Object FullName | Select-Object -Last 1
    if (!$tool) { throw "Required tool missing: $toolName" }
    $tool.DirectoryName
}
$env:PATH = (@((Split-Path $python)) + $toolDirectories + @($env:PATH)) -join ';'
& $python (Join-Path $IdfPath 'tools/idf.py') -C $project -B $Output --no-ccache `
    -D IDF_TARGET=esp32 -D "SDKCONFIG=$Output/sdkconfig" `
    -D "SDKCONFIG_DEFAULTS=$project/sdkconfig.defaults" build
if ($LASTEXITCODE) { throw "Guest build failed: $LASTEXITCODE" }
