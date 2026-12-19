# Builds and runs the Linux load test (tests/load_test.c) against out/<mod>/<variant>/<mod>.so (run build.ps1 -Target linux first).
# One host exe per variant, linking that variant's generated site table, so the expected hooks come from the table the .so was built from.
# One line per check per variant; exits non-zero on any failure. Linux only (gcc, the .so files).
param([string]$ExtraDefine = '', [string]$ExpectOneMore = '')   # -ExtraDefine: a gcc flag added to the host build   # -ExpectOneMore: 'mod/variant,...' that expect one hook more than the site table has (the red check: must make the run fail)
$ErrorActionPreference = 'Stop'
$rt = Split-Path -Parent $PSScriptRoot
$work = Join-Path ([IO.Path]::GetTempPath()) ("hhs-load-test-" + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $work | Out-Null
$bad = 0
# mod id, so name, hook count in the committed site table, variants
$cases = @(
    @{ id = 'armory'; so = 'HyruleArmory.so'; hooks = 2; variants = @('nintendo', 'playstation', 'xbox'); define = @() },
    @{ id = 'sync'; so = 'HyruleArmorySync.so'; hooks = 18; variants = @('standard'); define = @('-DLOAD_MOD_SYNC') }
)
function Run([string]$exe, [string[]]$a) {
    $lines = & $exe @a 2>&1
    $code = $LASTEXITCODE
    $lines | ForEach-Object { Write-Output "$_" }
    if ($code -ne 0) { $script:bad++ }
}
try {
    if (-not (Get-Command gcc -ErrorAction SilentlyContinue)) { throw "gcc not found: install it (Debian/Ubuntu: apt install gcc)" }
    $base = @('-O1', '-std=gnu11', '-Wall', '-Wno-unused-function', '-DZSTD_DISABLE_ASM', '-DHHS_RUNTIME=1', '-rdynamic', '-I', (Join-Path $rt 'include'), '-I', (Join-Path $rt 'third_party'))
    $lib = Join-Path $work 'lib'; New-Item -ItemType Directory -Path $lib | Out-Null
    foreach ($c in $cases) {
        foreach ($v in $c.variants) {
            $n = $c.hooks + $(if ($ExpectOneMore.Split(',') -contains "$($c.id)/$v") { 1 } else { 0 })
            $flags = $base + $c.define + @("-DEXPECT_HOOKS=$n") + @($ExtraDefine | Where-Object { $_ })
            $so = Join-Path $rt "out/$($c.id)/$v/$($c.so)"
            if (-not (Test-Path -LiteralPath $so)) { throw "$so is missing: run build.ps1 first" }
            $exe = Join-Path $work "load_test_$($c.id)_$v"
            & gcc @flags (Join-Path $rt 'tests/load_test.c') (Join-Path $rt "gen/$($c.id)_${v}_sites.c") -o $exe -ldl
            if ($LASTEXITCODE) { throw "load test host build failed ($($c.id)/$v)" }
            Run $exe @("$($c.id)/$v", $so)
        }
    }
    # The shared-memory adapter (first Armory variant), and the call-site refusal (a stand-in mod whose only hook is HHS_RT_CALLSITES)
    $c = $cases[0]; $first = $c.variants[0]
    $flags = $base + $c.define + @("-DEXPECT_HOOKS=$($c.hooks)") + @($ExtraDefine | Where-Object { $_ })
    $exe = Join-Path $work 'load_test_misc'
    & gcc @flags (Join-Path $rt 'tests/load_test.c') (Join-Path $rt "gen/$($c.id)_${first}_sites.c") -o $exe -ldl
    if ($LASTEXITCODE) { throw "load test host build failed (misc)" }
    Run $exe @('--shm', (Join-Path $rt "out/$($c.id)/$first/$($c.so)"))
    $cs = Join-Path $lib 'callsite_mod.so'
    & gcc @flags -fPIC -shared -fvisibility=hidden -DCALLSITE_MOD (Join-Path $rt 'tests/load_test.c') (Join-Path $rt 'hhs_rt.c') -o $cs
    if ($LASTEXITCODE) { throw "call-site stand-in build failed" }
    Run $exe @('--callsite', $cs)
    # Sync's pure drawer rules (host logic test, no mod .so needed)
    $logic = Join-Path $work 'sync_logic_test'
    & gcc '-O1' '-std=gnu11' '-Wall' '-Werror' '-I' (Join-Path $rt '../src/mods/armory-sync/longshot/host') (Join-Path $rt 'tests/sync_logic_test.c') -o $logic -lm
    if ($LASTEXITCODE) { throw "sync logic test build failed" }
    Run $logic @()
    # Armory's pure top-right rules (host logic test)
    $alogic = Join-Path $work 'armory_logic_test'
    & gcc '-O1' '-std=gnu11' '-Wall' '-Werror' '-I' (Join-Path $rt '../src/mods/armory/longshot/host') (Join-Path $rt 'tests/armory_logic_test.c') -o $alogic -lm
    if ($LASTEXITCODE) { throw "armory logic test build failed" }
    Run $alogic @()
} finally {
    if ((Test-Path -LiteralPath $work) -and $work.Contains('hhs-load-test-')) { Remove-Item -LiteralPath $work -Recurse -Force }
}
if ($bad) { Write-Output "load test: FAILED ($bad run(s) with failures)"; exit 1 }
Write-Output "load test: all checks passed"
