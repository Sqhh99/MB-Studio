# The vcpkg binary cache of the CI, kept as one package in the GitHub
# container registry.
#
# Building Qt, GDAL, GMT and the other dependencies takes about an hour. The
# cache of GitHub Actions loses them easily: it drops what was not used for
# seven days, and what a pull request built is not visible to other branches.
# The registry has neither limit.
#
#   vcpkg-cache.ps1 restore    fetch the dependencies built before
#   vcpkg-cache.ps1 save       store them when new ones were built
#
# Neither fails the build: without the registry (for example in a pull request
# from a fork, which may not write to it) the dependencies are just built.
#
# Environment: VCPKG_BINARY_CACHE (directory), VCPKG_CACHE_IMAGE, VCPKG_CACHE_KEY,
# VCPKG_INSTALLED (save only), RUNNER_TEMP; "oras" on PATH and logged in.
param([Parameter(Mandatory)][ValidateSet('restore', 'save')][string]$Action)

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false

$cache = $env:VCPKG_BINARY_CACHE
$image = $env:VCPKG_CACHE_IMAGE.ToLowerInvariant()
$key = $env:VCPKG_CACHE_KEY
$work = Join-Path $env:RUNNER_TEMP 'vcpkg-cache'
$record = Join-Path $env:RUNNER_TEMP 'vcpkg-cache-restored.txt'  # the tag, then the packages
# (of Windows: another tar on PATH may take "D:" for the name of a computer)
$tar = if ($IsWindows) { "$env:SystemRoot\System32\tar.exe" } else { 'tar' }
$orasFlags = @($env:VCPKG_CACHE_ORAS_FLAGS -split ' ' | Where-Object { $_ })

# vcpkg names a package after its ABI hash: <first two digits>/<hash>.zip
function Get-Packages { @(Get-ChildItem $cache -Recurse -File -Filter *.zip | ForEach-Object BaseName | Sort-Object) }

function New-WorkDirectory {
  if (Test-Path $work) { Remove-Item $work -Recurse -Force }
  New-Item -ItemType Directory -Force $work | Out-Null
}

function Restore-Cache {
  New-Item -ItemType Directory -Force $cache | Out-Null
  $restored = ''
  # "latest" has at least the packages that a change of the inputs left alone
  foreach ($tag in $key, 'latest') {
    New-WorkDirectory
    & oras pull @orasFlags --no-tty --output $work "${image}:$tag" | Out-Host
    if ($LASTEXITCODE -eq 0 -and (Test-Path "$work/vcpkg-cache.tar")) {
      & $tar -xf "$work/vcpkg-cache.tar" -C $cache | Out-Host
      if ($LASTEXITCODE -ne 0) { throw "the archive of ${image}:$tag cannot be unpacked" }
      $restored = $tag
      break
    }
  }
  $packages = Get-Packages
  @($restored) + $packages | Set-Content $record
  if ($restored) { Write-Host "Restored $($packages.Count) packages from ${image}:$restored" }
  else { Write-Host "::notice::No vcpkg packages in ${image}: all dependencies are built, which takes about an hour" }
}

function Save-Cache {
  $before = @(if (Test-Path $record) { Get-Content $record } else { '' })
  $packages = Get-Packages
  if (-not $packages) { Write-Host 'No packages to save'; return }
  $new = @($packages | Where-Object { $_ -notin $before })
  if (-not $new -and $before[0] -eq $key) { Write-Host "Nothing new to save ($($packages.Count) packages)"; return }

  # Leave out packages that are no longer used. The ABI hash is the SHA-256 of
  # a file every installed package has. After a failed build, keep everything.
  $used = @(Get-ChildItem $env:VCPKG_INSTALLED -Recurse -File -Filter vcpkg_abi_info.txt -ErrorAction SilentlyContinue |
      ForEach-Object { (Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant() } | Sort-Object -Unique)
  $complete = $env:VCPKG_COMPLETE -eq 'true' -and $used -and -not ($used | Where-Object { $_ -notin $packages })
  $keep = if ($complete) { $used } else { $packages }

  New-WorkDirectory
  $list = Join-Path $work 'files.txt'
  [IO.File]::WriteAllText($list, (($keep | ForEach-Object { "$($_.Substring(0, 2))/$_.zip`n" }) -join ''))
  & $tar -cf "$work/vcpkg-cache.tar" -C $cache -T $list | Out-Host
  if ($LASTEXITCODE -ne 0) { throw 'the archive cannot be written' }
  Push-Location $work
  try {
    # (the packages are compressed already)
    & oras push @orasFlags --no-tty "${image}:$key,latest" `
      --artifact-type application/vnd.mbstudio.vcpkg-cache `
      --annotation "org.opencontainers.image.source=$env:GITHUB_SERVER_URL/$env:GITHUB_REPOSITORY" `
      --annotation 'org.opencontainers.image.description=Dependencies of MB-Studio for Windows, built by the CI' `
      'vcpkg-cache.tar:application/x-tar' | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'the registry did not accept the packages' }
  } finally { Pop-Location }
  Write-Host "Saved $(@($keep).Count) packages ($($new.Count) new) to ${image}:$key"
}

try {
  if ($Action -eq 'restore') { Restore-Cache } else { Save-Cache }
} catch {
  Write-Host "::warning::vcpkg cache, ${Action}: $_"
}
if (Test-Path $work) { Remove-Item $work -Recurse -Force }
exit 0
