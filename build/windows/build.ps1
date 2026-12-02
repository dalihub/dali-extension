[CmdletBinding()]
param(
  [ValidateSet("Debug", "Release")]
  [string]$Configuration = "Debug",
  [string]$VcpkgRoot = "",
  [switch]$Clean,
  [switch]$SkipLWEInstall,
  [switch]$RendererTests,
  [int]$Jobs = 8,
  [ValidateSet("LWE", "Chromium")]
  [string]$WebEngine = "LWE",
  [switch]$PluginTests
)

$ErrorActionPreference = "Stop"
$ExtensionRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$WorkspaceRoot = Split-Path -Parent $ExtensionRoot
$WindowsDependenciesRoot = $env:DALI_WINDOWS_DEPENDENCIES_ROOT
if(-not $WindowsDependenciesRoot)
{
  $WindowsDependenciesRoot = Join-Path $WorkspaceRoot "windows-dependencies"
}
$CommonScript = Join-Path $WindowsDependenciesRoot "vcpkg-script\dali-build-common.ps1"
if(-not (Test-Path -LiteralPath $CommonScript))
{
  throw "dali-build-common.ps1 not found: $CommonScript"
}
. $CommonScript

$EnvironmentConfiguration = $env:DALI_CONFIGURATION
if($EnvironmentConfiguration -and $EnvironmentConfiguration -ne $Configuration)
{
  throw "Requested $Configuration build does not match the $EnvironmentConfiguration DALi environment. Re-run the matching dali-env\setenv.ps1."
}
$SdkRoot = $env:DALI_WINDOWS_SDK_ROOT
$InstallPrefix = $env:DALI_PREFIX
if($SdkRoot -and -not $VcpkgRoot -and -not $env:DALI_VCPKG_ROOT -and
   (Test-Path -LiteralPath (Join-Path $SdkRoot "vcpkg\scripts\buildsystems\vcpkg.cmake")))
{
  $VcpkgRoot = Join-Path $SdkRoot "vcpkg"
}
$Context = New-DaliBuildContext `
  -WindowsDependenciesRoot $WindowsDependenciesRoot `
  -VcpkgRoot $VcpkgRoot `
  -InstallPrefix $InstallPrefix
if($SdkRoot)
{
  $Context.SdkRoot = $SdkRoot
}
Initialize-DaliBuildEnvironment -Context $Context

$CorePackage = Join-Path $Context.InstallPrefix "share\dali3-core"
$AdaptorPackage = Join-Path $Context.InstallPrefix "share\dali3-adaptor"
Assert-DaliPaths -Paths @(
  (Join-Path $CorePackage "dali3-core-config.cmake"),
  (Join-Path $AdaptorPackage "dali3-adaptor-config.cmake")
) -Description "DALi package; build dali-core and dali-adaptor first"
if($WebEngine -eq "Chromium")
{
  if($RendererTests -or $SkipLWEInstall)
  {
    throw "-RendererTests and -SkipLWEInstall apply to the LWE plugin."
  }
  $BuildDirectory = Join-Path $Context.BuildRoot "dali-extension\chromium-web-engine-plugin\$Configuration"
  $Arguments = (Get-DaliCommonCMakeArguments -Context $Context -Configuration $Configuration) + @(
    "-DDALI_CHROMIUM_BUILD_PLUGIN_TESTS=$($PluginTests.IsPresent)",
    "-Ddali3-core_DIR=$CorePackage",
    "-Ddali3-adaptor_DIR=$AdaptorPackage"
  )
  Invoke-DaliCMakeProject `
    -Name "dali-extension Chromium plugin ($Configuration)" `
    -SourceDirectory (Join-Path $PSScriptRoot "web-engine-chromium") `
    -BuildDirectory $BuildDirectory `
    -ConfigureArguments $Arguments `
    -Clean:$Clean `
    -Jobs $Jobs
  Assert-DaliPaths -Paths @((Join-Path $Context.InstallPrefix "bin\dali3-web-engine-chromium-plugin.dll")) `
    -Description "Installed Chromium plugin"
  if($PluginTests)
  {
    Invoke-DaliNative -Step "Chromium plugin loader test" -Command "ctest.exe" -Arguments @(
      "--test-dir", $BuildDirectory, "--output-on-failure", "--no-tests=error"
    )
  }
  return
}
if($PluginTests)
{
  throw "-PluginTests requires -WebEngine Chromium."
}

$ConfigurationName = $Configuration.ToLowerInvariant()
$ConfigurationRoot = Join-Path $Context.SdkRoot $ConfigurationName
$SdkStarfishRuntime = Join-Path $ConfigurationRoot "bin\Starfish.dll"
$InstalledStarfish = Join-Path $Context.InstallPrefix "bin\Starfish.dll"
$RequiredStarfishPaths = @(
  (Join-Path $ConfigurationRoot "include\LWEWebView.h"),
  (Join-Path $ConfigurationRoot "include\LWEWorker.h"),
  (Join-Path $ConfigurationRoot "include\PlatformIntegrationData.h"),
  (Join-Path $ConfigurationRoot "lib\Starfish.lib"),
  $SdkStarfishRuntime,
  $InstalledStarfish
)
if(-not $SkipLWEInstall)
{
  $StarfishInstaller = Join-Path $WindowsDependenciesRoot "install-lwe.ps1"
  if(-not (Test-Path -LiteralPath $StarfishInstaller -PathType Leaf))
  {
    throw "Starfish installer is missing: $StarfishInstaller"
  }
  $StarfishAssetName = "windows_build_windows-dali-x64-$ConfigurationName.zip"
  $StarfishReleaseUrl = "https://github.sec.samsung.net/lws/lwe_rel/releases/latest/download/$StarfishAssetName"
  Write-Host "Installing Starfish from the latest $Configuration release." -ForegroundColor Yellow
  & $StarfishInstaller `
    $StarfishReleaseUrl `
    -Configuration $Configuration `
    -SdkRoot $Context.SdkRoot `
    -DaliPrefix $Context.InstallPrefix `
    -ForceDownload
}
Assert-DaliPaths `
  -Paths $RequiredStarfishPaths `
  -Description "$Configuration Starfish SDK and runtime"
$SdkStarfishHash = (Get-FileHash -LiteralPath $SdkStarfishRuntime -Algorithm SHA256).Hash
$InstalledStarfishHash = (Get-FileHash -LiteralPath $InstalledStarfish -Algorithm SHA256).Hash
if($SdkStarfishHash -ne $InstalledStarfishHash)
{
  throw "Starfish.dll differs between the Windows SDK and DALi runtime directories."
}

$LWEConfigFile = Join-Path $ConfigurationRoot "bin\.starfish-config"
if(Test-Path -LiteralPath $LWEConfigFile)
{
  $LWEConfig = (Get-Content -LiteralPath $LWEConfigFile -Raw).Trim()
  $LWEBuiltConfiguration = $LWEConfig

  # Older SDKs stored only the configuration name. Current SDKs use JSON for
  # build provenance, which is validated by windows-dependencies rather than
  # coupled to dali-extension.
  try
  {
    $LWEBuild = $LWEConfig | ConvertFrom-Json
    $ConfigurationProperty = $LWEBuild.PSObject.Properties["configuration"]
    if($ConfigurationProperty)
    {
      $LWEBuiltConfiguration = [string]$ConfigurationProperty.Value
    }
  }
  catch
  {
    # A plain Debug or Release marker is the legacy format.
  }

  if($LWEBuiltConfiguration -ne $Configuration)
  {
    throw "Starfish configuration mismatch: expected $Configuration, found $LWEBuiltConfiguration."
  }
}

$Arguments = (Get-DaliCommonCMakeArguments -Context $Context -Configuration $Configuration) + @(
  "-DDALI_LWE_BUILD_RENDERER_TESTS=$($RendererTests.IsPresent)",
  "-Ddali3-core_DIR=$CorePackage",
  "-Ddali3-adaptor_DIR=$AdaptorPackage",
  "-DLWE_INCLUDE_DIR=$(Join-Path $ConfigurationRoot 'include')",
  "-DSTARFISH_LIBRARY=$(Join-Path $ConfigurationRoot 'lib\Starfish.lib')"
)

Invoke-DaliCMakeProject `
  -Name "dali-extension LWE plugin ($Configuration)" `
  -SourceDirectory $PSScriptRoot `
  -BuildDirectory (Join-Path $Context.BuildRoot "dali-extension\lwe-web-engine-plugin") `
  -ConfigureArguments $Arguments `
  -Clean:$Clean `
  -Jobs $Jobs

$InstalledPlugin = Join-Path $Context.InstallPrefix "bin\dali3-web-engine-lwe-plugin.dll"
$InstalledRuntimePaths = @(
  $InstalledPlugin,
  $InstalledStarfish,
  (Join-Path $Context.InstallPrefix "bin\libEGL.dll"),
  (Join-Path $Context.InstallPrefix "bin\libGLESv2.dll")
)
if($Configuration -eq "Debug")
{
  $InstalledRuntimePaths += (Join-Path $Context.InstallPrefix "bin\dali3-web-engine-lwe-plugin.pdb")
}
Assert-DaliPaths -Paths $InstalledRuntimePaths -Description "Installed LWE ANGLE runtime"
Write-Host "`nLWE web-engine plugin ($Configuration) installed in $InstalledPlugin" -ForegroundColor Green

if($RendererTests)
{
  Invoke-DaliNative -Step "LWE ANGLE renderer tests" -Command "ctest.exe" -Arguments @(
    "--test-dir", (Join-Path $Context.BuildRoot "dali-extension\lwe-web-engine-plugin"),
    "--output-on-failure"
  )
}
