# Build the small transient onboarding labels directly into the native library.
$ErrorActionPreference='Stop'
$dir=Join-Path $PSScriptRoot 'build'
$null=New-Item -ItemType Directory -Force $dir
Add-Type -AssemblyName System.Drawing
$phrases=@('左手捏合  推开','右手捏合  吸引','双手捏住靠近  倒流','张开双手靠近  切换空间','开启手部追踪即可操控','张开双手靠近  召回银河')
$bmp=[Drawing.Bitmap]::new(512,384)
$g=[Drawing.Graphics]::FromImage($bmp)
$font=[Drawing.Font]::new('Microsoft YaHei',36,[Drawing.FontStyle]::Regular,[Drawing.GraphicsUnit]::Pixel)
$style=[Drawing.StringFormat]::new()
$style.Alignment=$style.LineAlignment=[Drawing.StringAlignment]::Center
$g.TextRenderingHint=[Drawing.Text.TextRenderingHint]::AntiAliasGridFit
$g.Clear([Drawing.Color]::Black)
try {
    for ($i=0;$i -lt $phrases.Length;++$i) {
        $pos=[Drawing.PointF]::new(256,32+64*$i)
        $g.DrawString($phrases[$i],$font,[Drawing.Brushes]::White,$pos,$style)
    }
    $bits=$bmp.LockBits([Drawing.Rectangle]::new(0,0,512,384),'ReadOnly','Format32bppArgb')
    $raw=[byte[]]::new(786432)
    [Runtime.InteropServices.Marshal]::Copy($bits.Scan0,$raw,0,$raw.Length)
    $bmp.UnlockBits($bits)
    $atlas=[byte[]]::new(196608)
    for ($i=0;$i -lt $atlas.Length;++$i){$atlas[$i]=$raw[4*$i]}
    $writer=[IO.StreamWriter]::new("$dir/labels.h",$false)
    try {
        $writer.WriteLine('static const unsigned char labels[]={')
        for ($i=0;$i -lt $atlas.Length;$i+=128){
            $writer.WriteLine(($atlas[$i..($i+127)] -join ',')+',')
        }
        $writer.WriteLine('};')
    } finally { $writer.Dispose() }
} finally {
    $style.Dispose()
    $font.Dispose()
    $g.Dispose()
    $bmp.Dispose()
}
