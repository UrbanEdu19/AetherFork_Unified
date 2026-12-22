param([string]$Dump, [string]$Background, [string]$Out, [int]$W = 3840, [int]$H = 2160)
# Paints a hud_dump.txt (the wardrobe core's hcdump) over a screenshot: R x y w h r g b a / T x y scale font align r g b a text.
# Text: the overlay draws scale * 0.06 of the screen height per line; faces Segoe UI, Segoe UI Bold, Bahnschrift.
Add-Type -AssemblyName System.Drawing
$bmp = New-Object System.Drawing.Bitmap $W, $H
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = 'None'
$g.TextRenderingHint = 'AntiAliasGridFit'
if ($Background -and (Test-Path $Background)) { $bg = [System.Drawing.Image]::FromFile($Background); $g.DrawImage($bg, 0, 0, $W, $H); $bg.Dispose() }
foreach ($line in [IO.File]::ReadAllLines($Dump, [Text.Encoding]::UTF8)) {
    $p = $line.Split(' ')
    if ($p[0] -eq 'R') {
        $c = [System.Drawing.Color]::FromArgb([int]$p[8], [int]$p[5], [int]$p[6], [int]$p[7])
        $br = New-Object System.Drawing.SolidBrush $c
        # pixels whose centres are inside, as a GPU fills a rectangle (fractional edges otherwise leave seams)
        $x0 = [Math]::Ceiling([float]$p[1] * $W - 0.5); $x1 = [Math]::Ceiling(([float]$p[1] + [float]$p[3]) * $W - 0.5)
        $y0 = [Math]::Ceiling([float]$p[2] * $H - 0.5); $y1 = [Math]::Ceiling(([float]$p[2] + [float]$p[4]) * $H - 0.5)
        if ($x1 -gt $x0 -and $y1 -gt $y0) { $g.FillRectangle($br, [int]$x0, [int]$y0, [int]($x1 - $x0), [int]($y1 - $y0)) }
        $br.Dispose()
    } elseif ($p[0] -eq 'T') {
        $x = [float]$p[1] * $W; $y = [float]$p[2] * $H; $scale = [float]$p[3]; $face = [int]$p[4]; $align = [int]$p[5]
        $c = [System.Drawing.Color]::FromArgb([int]$p[9], [int]$p[6], [int]$p[7], [int]$p[8])
        $text = ($p[10..($p.Length - 1)] -join ' ')
        $lineH = $scale * 0.06 * $H
        # as ImGui sets text (stb_truetype): the line is (ascent - descent) of the face's hhea, the baseline its ascent
        # below the line's top; per face: units per em, hhea ascent, descent (segoeui / segoeuib / bahnschrift)
        $m = @(@(2048, 2210, -514), @(2048, 2210, -514), @(2048, 1626, -422))[[Math]::Min(2, [Math]::Max(0, $face))]
        $span = $m[1] - $m[2]
        $emPx = $lineH * $m[0] / $span
        $baseline = $y + $m[1] * $lineH / $span
        $name = @('Segoe UI', 'Segoe UI', 'Bahnschrift')[[Math]::Min(2, [Math]::Max(0, $face))]
        $style = if ($face -eq 1) { [System.Drawing.FontStyle]::Bold } else { [System.Drawing.FontStyle]::Regular }
        if ($emPx -lt 1) { continue }
        $font = New-Object System.Drawing.Font $name, $emPx, $style, ([System.Drawing.GraphicsUnit]::Pixel)
        $fam = $font.FontFamily
        $drawY = $baseline - $fam.GetCellAscent($style) * $emPx / $fam.GetEmHeight($style)
        $fmt = [System.Drawing.StringFormat]::GenericTypographic
        $br = New-Object System.Drawing.SolidBrush $c
        $textW = $g.MeasureString($text, $font, 100000, $fmt).Width
        $left = $x
        if ($align -eq 1) { $left = $x - $textW / 2 }
        if ($align -eq 2) { $left = $x - $textW }
        $g.DrawString($text, $font, $br, [float]$left, [float]$drawY, $fmt)
        $br.Dispose(); $font.Dispose()
    }
}
$bmp.Save($Out, [System.Drawing.Imaging.ImageFormat]::Png)
$g.Dispose(); $bmp.Dispose()
