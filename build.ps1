param([string]$LLVM = $env:LLVM_BIN, [string]$OutputDirectory = 'build/release', [switch]$UpdateNative, [switch]$Verify)
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
if ($UpdateNative -and $Verify) { throw 'Cannot update the repository DLL in verification mode' }
if ($UpdateNative) {
    $script = Get-Content ToggleKrisp.js -Raw
    if ($script -notmatch '(?m)^// @version (\d+\.\d+\.\d+)\r?$') { throw 'Missing plugin version' }
    $tag = "v$($Matches[1])"
    if ((Test-Path .git) -and (git tag --list $tag) -eq $tag) { throw "Release $tag already exists. Bump @version in ToggleKrisp.js before rebuilding the release DLL." }
}
if (!$LLVM) { $LLVM = Split-Path (Get-Command clang.exe).Source }
$clang = Join-Path $LLVM 'clang.exe'
$lld = Join-Path $LLVM 'lld.exe'
function Invoke-KrispTool([string]$Program, [string[]]$Parameters) {
    & $Program @Parameters
    if ($LASTEXITCODE -ne 0) { throw "$Program failed ($LASTEXITCODE)" }
}
New-Item -ItemType Directory -Force build | Out-Null
Invoke-KrispTool $lld @('-flavor','link','/lib','/def:native\kernel32.def','/machine:x64','/out:build\kernel32.lib')
Invoke-KrispTool $lld @('-flavor','link','/lib','/def:native\winmm.def','/machine:x64','/out:build\winmm.lib')
foreach ($unit in @('test','voice')) {
    Invoke-KrispTool $clang @('--target=x86_64-pc-windows-msvc','-std=c17','-O2','-Wall','-Wextra','-Werror','-ffreestanding','-fno-builtin','-fno-strict-aliasing','-c',"native\$unit.c",'-o',"build\$unit.obj")
}
Invoke-KrispTool $lld @('-flavor','link','/subsystem:console','/entry:mainCRTStartup','/nodefaultlib','/out:build\test.exe','build\test.obj','build\kernel32.lib','build\winmm.lib')
Invoke-KrispTool '.\build\test.exe' @()
Invoke-KrispTool $lld @('-flavor','link','/dll','/noentry','/nodefaultlib','/dynamicbase','/nxcompat','/timestamp:0','/out:build\ToggleKrisp.dll','build\voice.obj','build\kernel32.lib','build\winmm.lib')

if ($UpdateNative) {
    Copy-Item build/ToggleKrisp.dll native/ToggleKrisp.dll -Force
    $fingerprint = node.exe verify-release.js --native-source-hash
    if ($LASTEXITCODE) { throw 'Native source fingerprint failed' }
    [IO.File]::WriteAllText("$PWD/native/source.sha256", "$fingerprint`n", [Text.UTF8Encoding]::new($false))
}

# The compiler used by CI can produce different DLL bytes. Test its build,
# but package only the explicitly versioned DLL committed alongside the JS.
& "$PSScriptRoot/package.ps1" -OutputDirectory $OutputDirectory -Verify:$Verify
