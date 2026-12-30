param([Parameter(Mandatory)][string]$Capsule,
      [Parameter(Mandatory)][string]$ManifestHash,
      [Parameter(Mandatory)][string]$ReviewPath,
      [Parameter(Mandatory)][string]$ReviewHash)
$ErrorActionPreference = 'Stop'
$cacheManifest = Join-Path $Capsule 'plan.json'
if ((Get-FileHash -LiteralPath $cacheManifest -Algorithm SHA256).Hash.ToLowerInvariant() -ne $ManifestHash) { throw 'Frozen manifest changed' }
if ((Get-FileHash -LiteralPath $ReviewPath -Algorithm SHA256).Hash.ToLowerInvariant() -ne $ReviewHash) { throw 'Independent review changed' }
$cachePlan = Get-Content -LiteralPath $cacheManifest -Raw | ConvertFrom-Json
$cacheReview = Get-Content -LiteralPath $ReviewPath -Raw | ConvertFrom-Json
if (-not $cacheReview.executionAdmitted -or $cacheReview.manifestSha256 -ne $ManifestHash) { throw 'Exact B1 admission absent' }
if ((Get-FileHash -LiteralPath $PSCommandPath -Algorithm SHA256).Hash.ToLowerInvariant() -ne $cachePlan.files.$PSCommandPath) { throw 'Launch route changed' }
if ((Join-Path $PSHOME 'pwsh.exe') -ne $cachePlan.launch_parent) { throw 'Unreviewed NoProfile parent' }
if ((Test-Path -LiteralPath (Join-Path $Capsule 'build')) -or (Test-Path -LiteralPath (Join-Path $Capsule 'run'))) { throw 'Build output is not fresh' }
$cacheOverrides = @(
    'PYTHONPATH','PYTHONHOME','PYTHONUSERBASE','PYTHONSTARTUP','PYTHONINSPECT',
    'GCC_EXEC_PREFIX','CPATH','C_INCLUDE_PATH','CPLUS_INCLUDE_PATH','LIBRARY_PATH',
    'COMPILER_PATH','COLLECT_GCC_OPTIONS','CFLAGS','CPPFLAGS','CXXFLAGS','LDFLAGS',
    'BASH_ENV','ENV','CC','CXX','AR','AS','LD','LD_PRELOAD','LD_LIBRARY_PATH',
    'CONFIG_SITE','MAKEFLAGS','NINJAFLAGS','PKG_CONFIG','PKG_CONFIG_PATH','PKG_CONFIG_LIBDIR'
)
foreach ($cacheName in $cacheOverrides) {
    if ([Environment]::GetEnvironmentVariable($cacheName,'Process')) { throw 'Nonempty Python/compiler/Bash startup override' }
}
$cacheActors = @(Get-Process)
$cacheBackends = @($cacheActors | Where-Object { $_.ProcessName -in @('cc1','cc1plus','clang','clang++','rustc','lto1','ld','ld.lld') }).Count
$cacheGuests = @($cacheActors | Where-Object { $_.ProcessName -like 'qemu-system-*' }).Count
if ($cacheBackends + 2 -gt [Environment]::ProcessorCount) { throw 'Aggregate backend capacity refused' }
$cacheLimit = (Get-Content -LiteralPath $cachePlan.guest_config -Raw | ConvertFrom-Json).QEMU_MAX_CONCURRENT
if ([string]$cacheLimit -notmatch '^[1-9][0-9]*$' -or $cacheLimit -ne $cachePlan.guest_limit) { throw 'Shared positive guest limit changed' }
if ($cacheGuests -gt $cacheLimit) { throw 'Shared guest capacity already exceeded' }
[pscustomobject]@{utc=[DateTime]::UtcNow.ToString('o');compiler_backends=$cacheBackends;guest_actors=$cacheGuests;manifest=$ManifestHash} | ConvertTo-Json -Compress
foreach ($cacheProperty in $cachePlan.owner_environment.PSObject.Properties) {
    [Environment]::SetEnvironmentVariable($cacheProperty.Name,[string]$cacheProperty.Value,'Process')
}
[Environment]::SetEnvironmentVariable('MSYSTEM',$null,'Process')
Set-Location -LiteralPath $Capsule
& $cachePlan.python -I -S -B (Join-Path $Capsule 'owner/run_esp32_flash_cache_build.py') $Capsule $ManifestHash
exit $LASTEXITCODE
