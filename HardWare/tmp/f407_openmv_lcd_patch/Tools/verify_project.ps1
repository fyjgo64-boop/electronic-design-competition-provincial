param(
    [string]$ProjectRoot = (Split-Path -Parent $PSScriptRoot)
)

$ErrorActionPreference = 'Stop'
$projectPath = Join-Path $ProjectRoot 'Project\MDK-ARM\STM32F407VET6_H_Car.uvprojx'
$projectDir = Split-Path -Parent $projectPath
$errors = [System.Collections.Generic.List[string]]::new()

if (-not (Test-Path -LiteralPath $projectPath)) {
    throw "Missing project: $projectPath"
}

[xml]$project = Get-Content -LiteralPath $projectPath
$target = $project.Project.Targets.Target

if ($null -ne $project.SelectSingleNode('/Project/RTE/components/component')) {
    $errors.Add('Standalone project must not depend on RTE components.')
}

if ($target.TargetName -ne 'STM32F407VET6_H_Car') {
    $errors.Add("Unexpected target name: $($target.TargetName)")
}
if ($target.TargetOption.TargetCommonOption.Device -ne 'STM32F407VE') {
    $errors.Add("Unexpected device: $($target.TargetOption.TargetCommonOption.Device)")
}

$memory = $target.TargetOption.TargetArmAds.ArmAdsMisc.OnChipMemories
if ($memory.IROM.StartAddress -ne '0x8000000' -or $memory.IROM.Size -ne '0x80000') {
    $errors.Add('IROM must be 0x08000000/0x00080000 for STM32F407VE.')
}
if ($memory.IRAM.StartAddress -ne '0x20000000' -or $memory.IRAM.Size -ne '0x20000') {
    $errors.Add('IRAM must be 0x20000000/0x00020000 for STM32F407VE.')
}

foreach ($file in $target.Groups.Group.Files.File) {
    $path = [System.IO.Path]::GetFullPath((Join-Path $projectDir $file.FilePath))
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        $errors.Add("Missing project file: $($file.FilePath)")
    }
}

$includeText = $target.TargetOption.TargetArmAds.Cads.VariousControls.IncludePath
foreach ($include in $includeText -split ';') {
    $path = [System.IO.Path]::GetFullPath((Join-Path $projectDir $include))
    if (-not (Test-Path -LiteralPath $path -PathType Container)) {
        $errors.Add("Missing include directory: $include")
    }
}

$defines = $target.TargetOption.TargetArmAds.Cads.VariousControls.Define
foreach ($required in @('USE_STDPERIPH_DRIVER', 'STM32F40_41xxx', 'HSE_VALUE=8000000')) {
    if ($defines -notmatch [regex]::Escape($required)) {
        $errors.Add("Missing preprocessor definition: $required")
    }
}

$systemFile = Join-Path $ProjectRoot 'User\src\system_stm32f4xx.c'
$systemText = Get-Content -LiteralPath $systemFile -Raw
if ($systemText -notmatch '#define PLL_M\s+8') {
    $errors.Add('8 MHz HSE needs PLL_M=8 in the working system file.')
}

$userSources = Get-ChildItem -LiteralPath (Join-Path $ProjectRoot 'User') -Recurse -File
$halMix = $userSources | Select-String -Pattern '#include\s+"stm32f4xx_hal' -ErrorAction SilentlyContinue
if ($halMix) {
    $errors.Add('HAL and SPL must not be mixed in User sources.')
}

$timHeader = Get-Content -LiteralPath (Join-Path $ProjectRoot 'Libraries\STM32F4xx_StdPeriph_Driver\inc\stm32f4xx_tim.h') -Raw
foreach ($api in @('TIM_EncoderInterfaceConfig', 'TIM_ICInit', 'TIM_CtrlPWMOutputs')) {
    if ($timHeader -notmatch [regex]::Escape($api)) {
        $errors.Add("TIM SPL API not found: $api")
    }
}

if ($errors.Count -gt 0) {
    Write-Host 'PROJECT VERIFICATION FAILED'
    $errors | ForEach-Object { Write-Host " - $_" }
    exit 1
}

Write-Host 'PROJECT VERIFICATION PASSED'
Write-Host "Target: $($target.TargetName)"
Write-Host "Device: $($target.TargetOption.TargetCommonOption.Device)"
Write-Host "Build files: $(($target.Groups.Group.Files.File | Measure-Object).Count)"
Write-Host "Complete SPL source files: $((Get-ChildItem -LiteralPath (Join-Path $ProjectRoot 'Libraries\STM32F4xx_StdPeriph_Driver\src') -Filter '*.c').Count)"
Write-Host "Complete SPL headers: $((Get-ChildItem -LiteralPath (Join-Path $ProjectRoot 'Libraries\STM32F4xx_StdPeriph_Driver\inc') -Filter '*.h').Count)"
