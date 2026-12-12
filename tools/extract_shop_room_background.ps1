param(
    [string]$Source = (
        Join-Path $PSScriptRoot `
            "..\.asset-research\game-extract\animations\backgrounds\merchant_room\bottom\shop_merchant_bottom.png"
    ),
    [string]$Output = (
        Join-Path $PSScriptRoot `
            "..\Resources\asset-library\scenes\shop_merchant_room_hd.png"
    ),
    [int]$OutputWidth = 4096
)

$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing

$sourcePath = (Resolve-Path -LiteralPath $Source).Path
$outputPath = [System.IO.Path]::GetFullPath($Output)

# The Godot atlas records the room background as "bg" at:
# bounds: 3,2122,5120,2400. Extracting that region removes the surrounding
# transparent whitespace that made the old 512x512 preview look washed out.
$region = New-Object System.Drawing.Rectangle 3, 2122, 5120, 2400

$sourceImage = [System.Drawing.Bitmap]::FromFile($sourcePath)
$cropped = $null
$resized = $null
$graphics = $null
try {
    if ($sourceImage.Width -lt ($region.X + $region.Width) -or
        $sourceImage.Height -lt ($region.Y + $region.Height)) {
        throw "Shop source texture is smaller than the atlas background region."
    }

    $cropped = $sourceImage.Clone(
        $region,
        [System.Drawing.Imaging.PixelFormat]::Format32bppArgb
    )
    $outputHeight = [int][Math]::Round(
        $OutputWidth * $cropped.Height / $cropped.Width
    )
    $resized = New-Object System.Drawing.Bitmap $OutputWidth, $outputHeight
    $graphics = [System.Drawing.Graphics]::FromImage($resized)
    $graphics.CompositingMode =
        [System.Drawing.Drawing2D.CompositingMode]::SourceCopy
    $graphics.CompositingQuality =
        [System.Drawing.Drawing2D.CompositingQuality]::HighQuality
    $graphics.InterpolationMode =
        [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $graphics.PixelOffsetMode =
        [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $graphics.SmoothingMode =
        [System.Drawing.Drawing2D.SmoothingMode]::HighQuality
    $graphics.DrawImage(
        $cropped,
        (New-Object System.Drawing.Rectangle 0, 0, $OutputWidth, $outputHeight)
    )

    $outputDirectory = [System.IO.Path]::GetDirectoryName($outputPath)
    [System.IO.Directory]::CreateDirectory($outputDirectory) | Out-Null
    $resized.Save(
        $outputPath,
        [System.Drawing.Imaging.ImageFormat]::Png
    )
} finally {
    if ($graphics) { $graphics.Dispose() }
    if ($resized) { $resized.Dispose() }
    if ($cropped) { $cropped.Dispose() }
    $sourceImage.Dispose()
}

Write-Host "Extracted shop room background: $outputPath (${OutputWidth}x$outputHeight)"
