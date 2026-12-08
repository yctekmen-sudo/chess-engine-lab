param([switch]$GpuIdleConfirmed)
$ErrorActionPreference = 'Stop'
if (-not $GpuIdleConfirmed) { throw 'Verify no active IART/CG-NNUE, other TKE or competing GPU workload (Windows and WSL), then supply -GpuIdleConfirmed.' }
$Downloads = Join-Path $env:USERPROFILE 'Downloads'
$LinuxKit = (wsl.exe --exec wslpath -a $PSScriptRoot | Select-Object -Last 1).Trim()
if ($LASTEXITCODE -ne 0 -or -not $LinuxKit) { throw 'Could not resolve WSL kit path.' }
$LinuxDownloads = (wsl.exe --exec wslpath -a $Downloads | Select-Object -Last 1).Trim()
if ($LASTEXITCODE -ne 0 -or -not $LinuxDownloads) { throw 'Could not resolve Downloads path.' }
$RunMode = "resume"
wsl.exe --exec bash "$LinuxKit/run-wsl.sh" "$LinuxDownloads" $RunMode
$Code = $LASTEXITCODE
if ($Code -ne 0) { Write-Host 'Run stopped. Upload newly generated TKE0a2e2i-v1-partial-evidence.zip if present, otherwise send terminal output.'; exit $Code }
Write-Host "Evidence ZIP: $(Join-Path $Downloads 'TKE0a2e2i-v1-evidence.zip')"
