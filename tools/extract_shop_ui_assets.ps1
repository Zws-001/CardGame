param(
    [string]$GameExtract = (
        Join-Path $PSScriptRoot "..\.asset-research\game-extract"
    ),
    [string]$AssetLibrary = (
        Join-Path $PSScriptRoot "..\Resources\asset-library"
    )
)

$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing

$copies = @(
    @{
        Source = Join-Path $GameExtract "images\rooms\merchant_room\shop_rug.png"
        Destination = Join-Path $AssetLibrary "scenes\shop_inventory_rug.png"
    },
    @{
        Source = Join-Path $GameExtract "images\relics\medical_kit.png"
        Destination = Join-Path $AssetLibrary "relics\field_kit.png"
    },
    @{
        Source = Join-Path $GameExtract "images\relics\medicinal_pouch.png"
        Destination = Join-Path $AssetLibrary "relics\spare_pouch.png"
    }
)

foreach ($copy in $copies) {
    $source = (Resolve-Path -LiteralPath $copy.Source).Path
    $destination = [System.IO.Path]::GetFullPath($copy.Destination)
    [System.IO.Directory]::CreateDirectory(
        [System.IO.Path]::GetDirectoryName($destination)
    ) | Out-Null
    Copy-Item -LiteralPath $source -Destination $destination -Force
    Write-Host "Extracted shop UI asset: $destination"
}

$proceedSource = (
    Resolve-Path -LiteralPath (
        Join-Path $GameExtract "images\atlases\ui_atlas_1.png")
).Path
$proceedDestination = [System.IO.Path]::GetFullPath(
    (Join-Path $AssetLibrary "ui\proceed_button.png")
)
$proceedImage = [System.Drawing.Bitmap]::FromFile($proceedSource)
try {
    $region = New-Object System.Drawing.Rectangle 1, 185, 381, 178
    $crop = $proceedImage.Clone(
        $region,
        [System.Drawing.Imaging.PixelFormat]::Format32bppArgb
    )
    try {
        $crop.Save(
            $proceedDestination,
            [System.Drawing.Imaging.ImageFormat]::Png
        )
    } finally {
        $crop.Dispose()
    }
} finally {
    $proceedImage.Dispose()
}
Write-Host "Extracted shop UI asset: $proceedDestination"
