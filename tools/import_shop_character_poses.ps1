param(
    [string]$IroncladSource = (
        "C:\Users\liu13\AppData\Local\Temp\codex-clipboard-0ffb550b-5122-49c4-9130-e0c35c9cf4b2.png"
    ),
    [string]$SilentSource = (
        "C:\Users\liu13\AppData\Local\Temp\codex-clipboard-f24336f7-d41f-4639-bfad-d11867c6b903.png"
    ),
    [string]$AssetLibrary = (
        Join-Path $PSScriptRoot "..\Resources\asset-library"
    )
)

$ErrorActionPreference = "Stop"

$copies = @(
    @{
        Source = $IroncladSource
        Destination = Join-Path $AssetLibrary "characters\shop_ironclad.png"
    },
    @{
        Source = $SilentSource
        Destination = Join-Path $AssetLibrary "characters\shop_silent.png"
    }
)

foreach ($copy in $copies) {
    $source = (Resolve-Path -LiteralPath $copy.Source).Path
    $destination = [System.IO.Path]::GetFullPath($copy.Destination)
    [System.IO.Directory]::CreateDirectory(
        [System.IO.Path]::GetDirectoryName($destination)
    ) | Out-Null
    Copy-Item -LiteralPath $source -Destination $destination -Force
    Write-Host "Imported shop character pose: $destination"
}
