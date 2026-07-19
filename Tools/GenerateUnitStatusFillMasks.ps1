param(
    [switch] $BackplateV6Only
)

$ErrorActionPreference = 'Stop'

Add-Type -AssemblyName System.Drawing

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$GrainPath = Join-Path $ProjectRoot 'SourceArt\UI\HUD\UnitStatus\Generated\T_UI_PlayerStatusFillGrain_v1.png'
$BackplateV1Path = Join-Path $ProjectRoot 'SourceArt\UI\HUD\UnitStatus\Generated\T_UI_PlayerStatusBars_InkBackplate_v1.png'
$OutputDirectory = Join-Path $ProjectRoot 'SourceArt\UI\HUD\UnitStatus\Generated'

if (-not (Test-Path -LiteralPath $GrainPath)) {
    throw "Missing grain source: $GrainPath"
}

if (-not (Test-Path -LiteralPath $BackplateV1Path)) {
    throw "Missing backplate source: $BackplateV1Path"
}

[System.IO.Directory]::CreateDirectory($OutputDirectory) | Out-Null
$Grain = [System.Drawing.Bitmap]::FromFile($GrainPath)

function New-UnitStatusFillMask {
    param(
        [Parameter(Mandatory)] [string] $Name,
        [Parameter(Mandatory)] [int] $Width,
        [Parameter(Mandatory)] [int] $Height,
        [Parameter(Mandatory)] [double] $TopInset,
        [Parameter(Mandatory)] [double] $BottomInset,
        [Parameter(Mandatory)] [double] $Roughness,
        [Parameter(Mandatory)] [double] $Phase,
        [Parameter(Mandatory)] [double] $TopLuminance,
        [Parameter(Mandatory)] [double] $BottomLuminance,
        [Parameter(Mandatory)] [double] $EdgeSoftness,
        [Parameter(Mandatory)] [double] $CapDepth,
        [Parameter(Mandatory)] [double] $CapRoughness
    )

    $Bitmap = New-Object System.Drawing.Bitmap(
        $Width,
        $Height,
        [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)

    try {
        for ($Y = 0; $Y -lt $Height; ++$Y) {
            for ($X = 0; $X -lt $Width; ++$X) {
                $U = if ($Width -gt 1) { $X / [double]($Width - 1) } else { 0.0 }
                $Top = $TopInset `
                    + [Math]::Sin(($U * 9.0 + $Phase) * [Math]::PI) * $Roughness `
                    + [Math]::Sin(($U * 31.0 + $Phase * 0.37) * [Math]::PI) * ($Roughness * 0.35)
                $Bottom = ($Height - 1 - $BottomInset) `
                    + [Math]::Sin(($U * 7.0 + $Phase * 0.61) * [Math]::PI) * ($Roughness * 0.85) `
                    + [Math]::Sin(($U * 27.0 + $Phase * 0.19) * [Math]::PI) * ($Roughness * 0.30)

                $Distance = [Math]::Min($Y - $Top, $Bottom - $Y)
                $Alpha = if ($Distance -le -1.0) {
                    0
                }
                elseif ($Distance -lt $EdgeSoftness) {
                    [int][Math]::Round([Math]::Max(0.0, [Math]::Min(1.0, ($Distance + 1.0) / ($EdgeSoftness + 1.0))) * 255.0)
                }
                else {
                    255
                }

                # The full-state cap follows the backplate's /-shaped right edge:
                # the upper edge reaches farther right, while the lower edge closes earlier.
                $Vertical = if ($Height -gt 1) { $Y / [double]($Height - 1) } else { 0.0 }
                $RightEdge = ($Width - 1) `
                    - $Vertical * $CapDepth `
                    + [Math]::Sin(($Vertical * 5.0 + $Phase) * [Math]::PI) * $CapRoughness
                $RightDistance = $RightEdge - $X
                $RightAlpha = if ($RightDistance -le -1.0) {
                    0
                }
                elseif ($RightDistance -lt $EdgeSoftness) {
                    [int][Math]::Round([Math]::Max(0.0, [Math]::Min(1.0, ($RightDistance + 1.0) / ($EdgeSoftness + 1.0))) * 255.0)
                }
                else {
                    255
                }
                $Alpha = [Math]::Min($Alpha, $RightAlpha)

                $GrainX = [Math]::Min($Grain.Width - 1, [int][Math]::Floor($U * ($Grain.Width - 1)))
                $GrainV = (($Y + 0.5) / [double]$Height + $Phase * 0.113) % 1.0
                $GrainY = [Math]::Min($Grain.Height - 1, [int][Math]::Floor($GrainV * ($Grain.Height - 1)))
                $Sample = $Grain.GetPixel($GrainX, $GrainY)
                $BaseLuminance = $TopLuminance + ($BottomLuminance - $TopLuminance) * $Vertical
                $Luminance = [int][Math]::Round([Math]::Max(0.0, [Math]::Min(255.0, $BaseLuminance + ($Sample.R - 128.0) * 0.12)))
                $Bitmap.SetPixel($X, $Y, [System.Drawing.Color]::FromArgb($Alpha, $Luminance, $Luminance, $Luminance))
            }
        }

        $OutputPath = Join-Path $OutputDirectory ($Name + '.png')
        $Bitmap.Save($OutputPath, [System.Drawing.Imaging.ImageFormat]::Png)
        Write-Output $OutputPath
    }
    finally {
        $Bitmap.Dispose()
    }
}

function New-UnitStatusBackplateV4 {
    $Source = [System.Drawing.Bitmap]::FromFile($BackplateV1Path)
    $Bitmap = New-Object System.Drawing.Bitmap(
        $Source.Width,
        $Source.Height,
        [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)

    try {
        for ($Y = 0; $Y -lt $Source.Height; ++$Y) {
            $OriginalRight = -1
            for ($X = $Source.Width - 1; $X -ge 0; --$X) {
                if ($Source.GetPixel($X, $Y).A -ge 16) {
                    $OriginalRight = $X
                    break
                }
            }

            if ($OriginalRight -lt 1) {
                continue
            }

            $TargetRight = if ($Y -lt 88) {
                1018 - [int][Math]::Round([Math]::Max(0, $Y - 58) * 0.40)
            }
            elseif ($Y -lt 145) {
                978 - [int][Math]::Round(($Y - 88) * 0.18)
            }
            elseif ($Y -lt 220) {
                942 - [int][Math]::Round(($Y - 145) * 0.90)
            }
            else {
                874 - [int][Math]::Round(($Y - 220) * 2.30)
            }
            $TargetRight = [Math]::Max(760, [Math]::Min($Source.Width - 1, $TargetRight))

            for ($X = 0; $X -le $TargetRight; ++$X) {
                $SourceX = [Math]::Min($OriginalRight, [int][Math]::Round($X * $OriginalRight / [double]$TargetRight))
                $Sample = $Source.GetPixel($SourceX, $Y)
                if ($Sample.A -eq 0) {
                    continue
                }

                $LeftOpacity = if ($X -lt 165) {
                    0.0
                }
                elseif ($X -lt 190) {
                    ($X - 165) / 25.0
                }
                else {
                    1.0
                }
                $Alpha = [int][Math]::Round($Sample.A * $LeftOpacity)
                if ($Alpha -le 0) {
                    continue
                }

                $Luminance = 0.2126 * $Sample.R + 0.7152 * $Sample.G + 0.0722 * $Sample.B
                $Neutral = [int][Math]::Round([Math]::Max(2.0, [Math]::Min(18.0, 2.0 + $Luminance * 0.20)))
                $Bitmap.SetPixel($X, $Y, [System.Drawing.Color]::FromArgb($Alpha, $Neutral, $Neutral, $Neutral))
            }
        }

        $OutputPath = Join-Path $OutputDirectory 'T_UI_PlayerStatusBars_InkBackplate_v4.png'
        $Bitmap.Save($OutputPath, [System.Drawing.Imaging.ImageFormat]::Png)
        Write-Output $OutputPath
    }
    finally {
        $Bitmap.Dispose()
        $Source.Dispose()
    }
}

function New-UnitStatusBackplateV5 {
    $Source = [System.Drawing.Bitmap]::FromFile($BackplateV1Path)
    $Bitmap = New-Object System.Drawing.Bitmap(
        $Source.Width,
        $Source.Height,
        [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)

    try {
        for ($Y = 0; $Y -lt $Source.Height; ++$Y) {
            $OriginalRight = -1
            for ($X = $Source.Width - 1; $X -ge 0; --$X) {
                if ($Source.GetPixel($X, $Y).A -ge 16) {
                    $OriginalRight = $X
                    break
                }
            }
            if ($OriginalRight -lt 1) {
                $OriginalRight = $Source.Width - 1
            }

            $TargetRight = if ($Y -lt 88) {
                1018 - [int][Math]::Round([Math]::Max(0, $Y - 58) * 0.40)
            }
            elseif ($Y -lt 145) {
                978 - [int][Math]::Round(($Y - 88) * 0.18)
            }
            elseif ($Y -lt 220) {
                942 - [int][Math]::Round(($Y - 145) * 0.90)
            }
            else {
                874 - [int][Math]::Round(($Y - 220) * 2.30)
            }
            $TargetRight = [Math]::Max(760, [Math]::Min($Source.Width - 1, $TargetRight))

            for ($X = 0; $X -le $TargetRight; ++$X) {
                $U = if ($Source.Width -gt 1) { $X / [double]($Source.Width - 1) } else { 0.0 }
                $SourceX = [Math]::Min($OriginalRight, [int][Math]::Round($X * $OriginalRight / [double]$TargetRight))
                $Sample = $Source.GetPixel($SourceX, $Y)

                $GrainX = [Math]::Min($Grain.Width - 1, [int][Math]::Floor($U * ($Grain.Width - 1)))
                $GrainY = [Math]::Min(
                    $Grain.Height - 1,
                    [int][Math]::Floor((($Y + 0.5) / [double]$Source.Height) * ($Grain.Height - 1)))
                $GrainSample = $Grain.GetPixel($GrainX, $GrainY)

                $SampleLuminance = 0.2126 * $Sample.R + 0.7152 * $Sample.G + 0.0722 * $Sample.B
                $GrainLuminance = 0.2126 * $GrainSample.R + 0.7152 * $GrainSample.G + 0.0722 * $GrainSample.B
                $Neutral = [int][Math]::Round([Math]::Max(
                    2.0,
                    [Math]::Min(18.0, 3.0 + $SampleLuminance * 0.12 + ($GrainLuminance - 128.0) * 0.025)))

                # Keep a continuous black ink body from the atlas top to bottom and from X=0.
                # Source alpha only strengthens the texture; it never punches transparent holes.
                $TextureAlpha = 222.0 + ($GrainLuminance - 128.0) * 0.10
                $SourceAlpha = 210.0 + $Sample.A * 0.18
                $BaseAlpha = [Math]::Max($TextureAlpha, $SourceAlpha)

                # Preserve the per-row /-shaped cap while keeping a soft ink-brush fringe.
                $RightOpacity = [Math]::Max(
                    0.0,
                    [Math]::Min(1.0, ($TargetRight - $X + 1.0) / 12.0))
                $Alpha = [int][Math]::Round([Math]::Max(
                    0.0,
                    [Math]::Min(255.0, $BaseAlpha * $RightOpacity)))

                if ($Alpha -gt 0) {
                    $Bitmap.SetPixel($X, $Y, [System.Drawing.Color]::FromArgb($Alpha, $Neutral, $Neutral, $Neutral))
                }
            }
        }

        $OutputPath = Join-Path $OutputDirectory 'T_UI_PlayerStatusBars_InkBackplate_v5.png'
        $Bitmap.Save($OutputPath, [System.Drawing.Imaging.ImageFormat]::Png)
        Write-Output $OutputPath
    }
    finally {
        $Bitmap.Dispose()
        $Source.Dispose()
    }
}

function New-UnitStatusBackplateV6 {
    $Source = [System.Drawing.Bitmap]::FromFile($BackplateV1Path)
    $Bitmap = New-Object System.Drawing.Bitmap(
        $Source.Width,
        $Source.Height,
        [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)

    try {
        for ($Y = 0; $Y -lt $Source.Height; ++$Y) {
            if ($Y -lt 88) {
                $BandTop = 0
                $BandHeight = 88
                $RightStart = 1018.0
                $CapDepth = 40.0
                $TopInset = 4.0
                $BottomInset = 5.0
                $Phase = 0.17
            }
            elseif ($Y -lt 145) {
                $BandTop = 88
                $BandHeight = 57
                $RightStart = 978.0
                $CapDepth = 36.0
                $TopInset = 3.0
                $BottomInset = 4.0
                $Phase = 0.43
            }
            else {
                $BandTop = 145
                $BandHeight = 111
                $RightStart = 942.0
                $CapDepth = 32.0
                $TopInset = 5.0
                $BottomInset = 7.0
                $Phase = 0.71
            }

            $LocalY = $Y - $BandTop
            $LocalV = if ($BandHeight -gt 1) { $LocalY / [double]($BandHeight - 1) } else { 0.0 }
            $RightRoughness = [Math]::Sin(($LocalV * 6.0 + $Phase) * [Math]::PI) * 2.5 `
                + [Math]::Sin(($LocalV * 17.0 + $Phase * 0.37) * [Math]::PI) * 0.9
            $TargetRight = [int][Math]::Round($RightStart - $LocalV * $CapDepth + $RightRoughness)
            $TargetRight = [Math]::Max(0, [Math]::Min($Source.Width - 1, $TargetRight))

            for ($X = 0; $X -le $TargetRight; ++$X) {
                $U = if ($Source.Width -gt 1) { $X / [double]($Source.Width - 1) } else { 0.0 }
                $GrainX = [Math]::Min($Grain.Width - 1, [int][Math]::Floor($U * ($Grain.Width - 1)))
                $GrainY = [Math]::Min(
                    $Grain.Height - 1,
                    [int][Math]::Floor((($Y + 0.5) / [double]$Source.Height) * ($Grain.Height - 1)))
                $GrainSample = $Grain.GetPixel($GrainX, $GrainY)
                $GrainLuminance = 0.2126 * $GrainSample.R + 0.7152 * $GrainSample.G + 0.0722 * $GrainSample.B

                $SourceX = [Math]::Min($Source.Width - 1, [int][Math]::Round($U * ($Source.Width - 1)))
                $Sample = $Source.GetPixel($SourceX, $Y)
                $SampleLuminance = 0.2126 * $Sample.R + 0.7152 * $Sample.G + 0.0722 * $Sample.B

                $TopEdge = $TopInset `
                    + [Math]::Sin(($U * 7.0 + $Phase) * [Math]::PI) * 1.35 `
                    + [Math]::Sin(($U * 29.0 + $Phase * 0.31) * [Math]::PI) * 0.55 `
                    + ($GrainLuminance - 128.0) * 0.006
                $BottomEdge = ($BandHeight - 1 - $BottomInset) `
                    + [Math]::Sin(($U * 6.0 + $Phase * 0.61) * [Math]::PI) * 1.20 `
                    + [Math]::Sin(($U * 23.0 + $Phase * 0.19) * [Math]::PI) * 0.50 `
                    + ($GrainLuminance - 128.0) * 0.005
                $EdgeDistance = [Math]::Min($LocalY - $TopEdge, $BottomEdge - $LocalY)
                $VerticalOpacity = [Math]::Max(
                    0.0,
                    [Math]::Min(1.0, ($EdgeDistance + 1.5) / 5.5))

                $RightOpacity = [Math]::Max(
                    0.0,
                    [Math]::Min(1.0, ($TargetRight - $X + 1.0) / 12.0))

                # Continuous ink in each band, with grain and source art modulating density.
                # Alpha never punches holes through the body, but remains translucent enough
                # to keep the watercolor texture visible against the game world.
                $TextureAlpha = 205.0 + ($GrainLuminance - 128.0) * 0.16 + $Sample.A * 0.08
                $BaseAlpha = [Math]::Max(175.0, [Math]::Min(238.0, $TextureAlpha))
                $Alpha = [int][Math]::Round([Math]::Max(
                    0.0,
                    [Math]::Min(255.0, $BaseAlpha * $VerticalOpacity * $RightOpacity)))

                $Neutral = [int][Math]::Round([Math]::Max(
                    2.0,
                    [Math]::Min(22.0, 4.0 + $SampleLuminance * 0.10 + ($GrainLuminance - 128.0) * 0.03)))

                if ($Alpha -gt 0) {
                    $Bitmap.SetPixel($X, $Y, [System.Drawing.Color]::FromArgb($Alpha, $Neutral, $Neutral, $Neutral))
                }
            }
        }

        $OutputPath = Join-Path $OutputDirectory 'T_UI_PlayerStatusBars_InkBackplate_v6.png'
        $Bitmap.Save($OutputPath, [System.Drawing.Imaging.ImageFormat]::Png)
        Write-Output $OutputPath
    }
    finally {
        $Bitmap.Dispose()
        $Source.Dispose()
    }
}

try {
    if ($BackplateV6Only) {
        New-UnitStatusBackplateV6
    }
    else {
        New-UnitStatusBackplateV4
        New-UnitStatusBackplateV5
        New-UnitStatusBackplateV6
        New-UnitStatusFillMask `
            -Name 'T_UI_PlayerStatusHealthFillMask_v4' `
            -Width 712 -Height 48 -TopInset 3.5 -BottomInset 5.0 -Roughness 0.40 -Phase 0.17 `
            -TopLuminance 90.0 -BottomLuminance 255.0 -EdgeSoftness 2.0 -CapDepth 34.0 -CapRoughness 1.5
        New-UnitStatusFillMask `
            -Name 'T_UI_PlayerStatusManaFillMask_v4' `
            -Width 700 -Height 44 -TopInset 4.5 -BottomInset 5.0 -Roughness 0.40 -Phase 0.43 `
            -TopLuminance 100.0 -BottomLuminance 255.0 -EdgeSoftness 2.0 -CapDepth 32.0 -CapRoughness 1.3
        New-UnitStatusFillMask `
            -Name 'T_UI_PlayerStatusStaminaFillMask_v4' `
            -Width 664 -Height 28 -TopInset 0.75 -BottomInset 5.0 -Roughness 0.35 -Phase 0.71 `
            -TopLuminance 130.0 -BottomLuminance 255.0 -EdgeSoftness 1.5 -CapDepth 30.0 -CapRoughness 1.0
    }
}
finally {
    $Grain.Dispose()
}
