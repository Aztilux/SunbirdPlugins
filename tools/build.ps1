param([Parameter(Mandatory)][string]$Plugin, [string]$LLVM = $env:LLVM_BIN, [string]$OutputDirectory, [switch]$UpdateNative, [switch]$Verify)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
Set-Location -LiteralPath $root
if (!(Test-Path -LiteralPath "$Plugin\plugin.json")) { throw "Unknown plugin '$Plugin'" }
$Plugin = (Get-Item -LiteralPath $Plugin).Name
if ($UpdateNative -and $Verify) { throw 'Cannot update the repository DLL in verification mode' }
if ($UpdateNative) {
    $script = Get-Content "$Plugin/$Plugin.js" -Raw
    if ($script -notmatch '(?m)^// @version (\d+\.\d+\.\d+)\r?$') { throw 'Missing plugin version' }
    $tag = "$Plugin-v$($Matches[1])"
    if ((git tag --list $tag) -eq $tag) { throw "Release $tag already exists. Bump @version in $Plugin.js before rebuilding the release DLL." }
}
if (!$LLVM) {
    $command = Get-Command clang.exe -ErrorAction SilentlyContinue
    $LLVM = if ($command) { Split-Path $command.Source } else { "$env:ProgramFiles\LLVM\bin" }
}
if (!(Test-Path -LiteralPath "$LLVM\clang.exe")) { throw "clang.exe not found in '$LLVM'. Install LLVM or pass -LLVM <directory>." }
$clang = Join-Path $LLVM 'clang.exe'
$lld = Join-Path $LLVM 'lld.exe'
function Invoke-Tool([string]$Program, [string[]]$Parameters) {
    & $Program @Parameters
    if ($LASTEXITCODE -ne 0) { throw "$Program failed ($LASTEXITCODE)" }
}
$native = "$Plugin\native"
$build = "build\$Plugin"
New-Item -ItemType Directory -Force $build | Out-Null
$libraries = @((Get-Content "$Plugin/plugin.json" -Raw | ConvertFrom-Json).libraries | ForEach-Object {
    Invoke-Tool $lld @('-flavor','link','/lib',"/def:$native\$_.def",'/machine:x64',"/out:$build\$_.lib") | Out-Host
    "$build\$_.lib"
})
foreach ($unit in @('test','voice')) {
    Invoke-Tool $clang @('--target=x86_64-pc-windows-msvc','-std=c17','-O2','-Wall','-Wextra','-Werror','-ffreestanding','-fno-builtin','-fno-strict-aliasing','-c',"$native\$unit.c",'-o',"$build\$unit.obj")
}
Invoke-Tool $lld (@('-flavor','link','/subsystem:console','/entry:mainCRTStartup','/nodefaultlib',"/out:$build\test.exe","$build\test.obj") + $libraries)
Invoke-Tool ".\$build\test.exe" @()
Invoke-Tool $lld (@('-flavor','link','/dll','/noentry','/nodefaultlib','/dynamicbase','/nxcompat','/timestamp:0',"/out:$build\$Plugin.dll","$build\voice.obj") + $libraries)

if ($UpdateNative) {
    Copy-Item "$build/$Plugin.dll" "$native/$Plugin.dll" -Force
    $fingerprint = node.exe tools/verify-release.js $Plugin --native-source-hash
    if ($LASTEXITCODE) { throw 'Native source fingerprint failed' }
    [IO.File]::WriteAllText("$root/$native/source.sha256", "$fingerprint`n", [Text.UTF8Encoding]::new($false))
}

# The compiler used by CI can produce different DLL bytes. Test its build,
# but package only the explicitly versioned DLL committed alongside the JS.
& "$PSScriptRoot/package.ps1" -Plugin $Plugin -OutputDirectory $OutputDirectory -Verify:$Verify
