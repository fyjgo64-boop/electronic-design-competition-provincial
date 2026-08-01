param(
    [string]$ProjectRoot = (Split-Path -Parent $PSScriptRoot)
)

$template = Join-Path $ProjectRoot 'Project\MDK-ARM\official_template.uvprojx'
$output = Join-Path $ProjectRoot 'Project\MDK-ARM\STM32F407VET6_H_Car.uvprojx'

[xml]$xml = Get-Content -LiteralPath $template
$sourceTarget = $xml.Project.Targets.Target |
    Where-Object { $_.TargetName -eq 'STM32F40_41xxx' } |
    Select-Object -First 1

if ($null -eq $sourceTarget) {
    throw 'Official STM32F40_41xxx target was not found.'
}

$target = $sourceTarget.CloneNode($true)
$targetsNode = $xml.SelectSingleNode('/Project/Targets')
$targetsNode.RemoveAll()
[void]$targetsNode.AppendChild($target)

# This standalone project vendors CMSIS/SPL locally and does not use RTE.
$rteNode = $xml.SelectSingleNode('/Project/RTE')
if ($null -ne $rteNode) {
    [void]$xml.Project.RemoveChild($rteNode)
}

$target.TargetName = 'STM32F407VET6_H_Car'
$common = $target.TargetOption.TargetCommonOption
$common.Device = 'STM32F407VE'
$common.Cpu = 'IRAM(0x20000000-0x2001FFFF) IRAM2(0x10000000-0x1000FFFF) IROM(0x08000000-0x0807FFFF) CLOCK(8000000) FPU2 CPUTYPE("Cortex-M4")'
$common.OutputDirectory = 'Objects\'
$common.OutputName = 'STM32F407VET6_H_Car'
$common.CreateHexFile = '1'
$common.TargetStatus.InvalidFlash = '0'

$ads = $target.TargetOption.TargetArmAds
$controls = $ads.Cads.VariousControls
$controls.MiscControls = '--C99'
$controls.Define = 'USE_STDPERIPH_DRIVER,STM32F40_41xxx,HSE_VALUE=8000000'
$controls.Undefine = ''
$controls.IncludePath = '..\..\User\inc;..\..\Libraries\CMSIS\Include;..\..\Libraries\CMSIS\Device\ST\STM32F4xx\Include;..\..\Libraries\STM32F4xx_StdPeriph_Driver\inc'

$mem = $ads.ArmAdsMisc.OnChipMemories
$mem.IRAM.StartAddress = '0x20000000'
$mem.IRAM.Size = '0x20000'
$mem.IROM.StartAddress = '0x8000000'
$mem.IROM.Size = '0x80000'
$mem.OCR_RVCT4.StartAddress = '0x8000000'
$mem.OCR_RVCT4.Size = '0x80000'
$mem.OCR_RVCT9.StartAddress = '0x20000000'
$mem.OCR_RVCT9.Size = '0x20000'

function Add-TextElement {
    param(
        [System.Xml.XmlNode]$Parent,
        [string]$Name,
        [string]$Value
    )
    $element = $xml.CreateElement($Name)
    $element.InnerText = $Value
    [void]$Parent.AppendChild($element)
}

function Add-Group {
    param(
        [string]$Name,
        [object[]]$Files
    )
    $group = $xml.CreateElement('Group')
    Add-TextElement -Parent $group -Name 'GroupName' -Value $Name
    $filesNode = $xml.CreateElement('Files')
    [void]$group.AppendChild($filesNode)

    foreach ($entry in $Files) {
        $file = $xml.CreateElement('File')
        Add-TextElement -Parent $file -Name 'FileName' -Value $entry.Name
        Add-TextElement -Parent $file -Name 'FileType' -Value ([string]$entry.Type)
        Add-TextElement -Parent $file -Name 'FilePath' -Value $entry.Path
        [void]$filesNode.AppendChild($file)
    }
    [void]$groupsNode.AppendChild($group)
}

$groupsNode = $target.SelectSingleNode('Groups')
$groupsNode.RemoveAll()

Add-Group 'Application' @(
    @{ Name='main.c'; Path='..\..\User\src\main.c'; Type=1 },
    @{ Name='app_h_control.c'; Path='..\..\User\src\app_h_control.c'; Type=1 },
    @{ Name='stm32f4xx_it.c'; Path='..\..\User\src\stm32f4xx_it.c'; Type=1 }
)

Add-Group 'BSP' @(
    @{ Name='bsp_time.c'; Path='..\..\User\src\bsp_time.c'; Type=1 },
    @{ Name='bsp_motor.c'; Path='..\..\User\src\bsp_motor.c'; Type=1 },
    @{ Name='bsp_servo.c'; Path='..\..\User\src\bsp_servo.c'; Type=1 },
    @{ Name='bsp_encoder.c'; Path='..\..\User\src\bsp_encoder.c'; Type=1 },
    @{ Name='bsp_uart.c'; Path='..\..\User\src\bsp_uart.c'; Type=1 },
    @{ Name='bsp_line_sensor.c'; Path='..\..\User\src\bsp_line_sensor.c'; Type=1 },
    @{ Name='bsp_buttons.c'; Path='..\..\User\src\bsp_buttons.c'; Type=1 },
    @{ Name='bsp_oled.c'; Path='..\..\User\src\bsp_oled.c'; Type=1 }
)

Add-Group 'CMSIS' @(
    @{ Name='system_stm32f4xx.c'; Path='..\..\User\src\system_stm32f4xx.c'; Type=1 }
)

Add-Group 'Startup' @(
    @{ Name='startup_stm32f40_41xxx.s'; Path='..\..\Startup\startup_stm32f40_41xxx.s'; Type=2 }
)

Add-Group 'STM32F4xx_StdPeriph_Driver' @(
    @{ Name='misc.c'; Path='..\..\Libraries\STM32F4xx_StdPeriph_Driver\src\misc.c'; Type=1 },
    @{ Name='stm32f4xx_gpio.c'; Path='..\..\Libraries\STM32F4xx_StdPeriph_Driver\src\stm32f4xx_gpio.c'; Type=1 },
    @{ Name='stm32f4xx_rcc.c'; Path='..\..\Libraries\STM32F4xx_StdPeriph_Driver\src\stm32f4xx_rcc.c'; Type=1 },
    @{ Name='stm32f4xx_spi.c'; Path='..\..\Libraries\STM32F4xx_StdPeriph_Driver\src\stm32f4xx_spi.c'; Type=1 },
    @{ Name='stm32f4xx_tim.c'; Path='..\..\Libraries\STM32F4xx_StdPeriph_Driver\src\stm32f4xx_tim.c'; Type=1 },
    @{ Name='stm32f4xx_usart.c'; Path='..\..\Libraries\STM32F4xx_StdPeriph_Driver\src\stm32f4xx_usart.c'; Type=1 }
)

Add-Group 'Documentation' @(
    @{ Name='README.md'; Path='..\..\README.md'; Type=5 },
    @{ Name='PINOUT.md'; Path='..\..\PINOUT.md'; Type=5 },
    @{ Name='H_CONTROL_TUNING.md'; Path='..\..\H_CONTROL_TUNING.md'; Type=5 },
    @{ Name='BUILD_STATUS.md'; Path='..\..\BUILD_STATUS.md'; Type=5 }
)

$settings = New-Object System.Xml.XmlWriterSettings
$settings.Indent = $true
$settings.Encoding = New-Object System.Text.UTF8Encoding($false)
$writer = [System.Xml.XmlWriter]::Create($output, $settings)
$xml.Save($writer)
$writer.Close()

Write-Host "Generated: $output"
