param([Parameter(Mandatory)][string]$Plugin, [string]$OutputDirectory, [switch]$Verify)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
Set-Location -LiteralPath $root
if (!(Test-Path -LiteralPath "$Plugin\plugin.json")) { throw "Unknown plugin '$Plugin'" }
$Plugin = (Get-Item -LiteralPath $Plugin).Name
if (!$OutputDirectory) { $OutputDirectory = "build/$Plugin/release" }
$source = "$root/$Plugin/$Plugin.js"
$dll = "$root/$Plugin/native/$Plugin.dll"
node.exe tools/verify-release.js $Plugin --verify-native-source
if ($LASTEXITCODE) { throw 'Native inputs are not up to date. Run tools/build.ps1 -UpdateNative.' }
$hash = (Get-FileHash $dll -Algorithm SHA256).Hash.ToLowerInvariant()
$original = [IO.File]::ReadAllText($source)
$content = $original.Replace("`r`n", "`n")
if ($content -notmatch '(?m)^// @version ((?:0|[1-9]\d*)\.(?:0|[1-9]\d*)\.(?:0|[1-9]\d*))$') { throw 'Missing or invalid plugin version (MAJOR.MINOR.PATCH)' }
$version = $Matches[1]
$versionPattern = '(?m)^  const version = "[^"\r\n]+";$'
$hashPattern = '(?m)^  const sha256 = "[a-f0-9]{64}";$'
if ([regex]::Matches($content,$versionPattern).Count -ne 1 -or [regex]::Matches($content,$hashPattern).Count -ne 1) { throw "Missing or duplicate version/hash constants in $Plugin.js" }
$content = [regex]::Replace($content,$versionPattern,"  const version = `"$version`";")
$content = [regex]::Replace($content,$hashPattern,"  const sha256 = `"$hash`";")
if ($content -cne $original) {
    if ($Verify) { throw "$Plugin.js version/hash is stale. Run tools/package.ps1 locally and commit the corrected JS." }
    [IO.File]::WriteAllText($source,$content,[Text.UTF8Encoding]::new($false))
}
$dist = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputDirectory)
$package = Join-Path $root "build/$Plugin/package-$([guid]::NewGuid())"
New-Item -ItemType Directory -Force $dist,"$package/native","$package/plugins" | Out-Null
$js = Join-Path $dist "$Plugin.js"
Copy-Item $source $js -Force
Copy-Item $dll $dist -Force
Copy-Item $js "$package/plugins/$Plugin.js" -Force
Copy-Item $dll "$package/native/$hash.dll" -Force
$entry = [ordered]@{
    name = $Plugin
    version = $version
    description = [regex]::Match($content,'(?m)^// @description (.+)').Groups[1].Value.Trim()
    platform = [regex]::Match($content,'(?m)^// @platform (.+)').Groups[1].Value.Trim()
    warning = (Get-Content "$Plugin/plugin.json" -Raw | ConvertFrom-Json).warning
    url = "https://github.com/Aztilux/SunbirdPlugins/releases/download/$Plugin-v$version/$Plugin.js"
    sha256 = (Get-FileHash $js -Algorithm SHA256).Hash.ToLowerInvariant()
}
[IO.File]::WriteAllText((Join-Path $dist 'external.json'), (ConvertTo-Json -InputObject @($entry)), [Text.UTF8Encoding]::new($false))
node.exe tools/check-package.js $Plugin --release-dir $dist
if ($LASTEXITCODE) { throw 'Plugin tests failed' }

$archive = "$dist/$Plugin-$version-Windows-x64.zip"
Compress-Archive -LiteralPath "$package/native","$package/plugins","$Plugin/README.md" -DestinationPath $archive -Force
& "$PSScriptRoot/tests/verify-archive.ps1" -Plugin $Plugin -Archive $archive -Script $js -Dll "$dist/$Plugin.dll" -Readme "$root/$Plugin/README.md"
